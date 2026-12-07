#include "kernel/io/files.h"
#include "kernel/memory_ops.h"
#include "kernel/mm/user_memory.h"
#include "kernel/startup/desktop.h"

uint8_t *task_user_span(struct process *p, uint32_t address, uint32_t size, bool writable)
{
    if (!size)
        return p->space.image;
    uint32_t offset = address - p->space.base;
    if (!address || offset >= p->space.size || size > p->space.size - offset)
        return 0;
    for (unsigned i = offset / NATIVE_PAGE; i <= (offset + size - 1) / NATIVE_PAGE; ++i) {
        uint32_t flags = p->space.access[i];
        if (!(flags & 1) || (writable && !(flags & 2)))
            return 0;
    }
    return p->space.image + offset;
}

int copy_path(struct process *p, uint32_t address, char path[256])
{
    for (unsigned i = 0; i < 256; ++i) {
        const uint8_t *byte = task_user_span(p, address + i, 1, false);
        if (!byte)
            return -EFAULT;
        path[i] = *byte;
        if (!path[i])
            return i ? 0 : -ENOENT;
    }
    return -ENAMETOOLONG;
}

static unsigned page_after_brk(const struct process *p)
{
    return (p->brk - p->space.base + NATIVE_PAGE - 1) / NATIVE_PAGE;
}

static void map(struct process *p, unsigned page, unsigned permissions)
{
    zero(p->space.image + page * NATIVE_PAGE, NATIVE_PAGE);
    native_page(&p->space, page, permissions);
}

uint32_t set_brk(struct process *p, uint32_t requested)
{
    if (requested < p->heap_start || requested > p->mmap_end)
        return p->brk;
    unsigned old = page_after_brk(p);
    unsigned next = (requested - p->space.base + NATIVE_PAGE - 1) / NATIVE_PAGE;
    for (unsigned page = old; page < next; ++page)
        if (p->space.access[page])
            return p->brk;
    while (old < next)
        map(p, old++, 3);
    while (old > next)
        native_page(&p->space, --old, 0);
    p->brk = requested;
    return requested;
}

static unsigned page_permissions(unsigned prot)
{
    return prot ? 1 | (prot & 2) : NATIVE_RESERVED;
}

int protect_pages(struct process *p, uint32_t address, unsigned length, unsigned prot)
{
    if (address < p->space.base || address % NATIVE_PAGE ||
        address >= p->space.base + p->space.size ||
        length > p->space.base + p->space.size - address || (prot & ~3u))
        return -EINVAL;
    unsigned first = (address - p->space.base) / NATIVE_PAGE;
    unsigned count = (length + NATIVE_PAGE - 1) / NATIVE_PAGE;
    for (unsigned i = 0; i < count; ++i)
        if (!p->space.access[first + i])
            return -ENOMEM;
    for (unsigned i = 0; i < count; ++i)
        native_page(&p->space, first + i, page_permissions(prot));
    return 0;
}

int mmap2(struct process *p, uint32_t address, uint32_t length, unsigned protection, unsigned flags,
              unsigned descriptor, uint32_t offset_pages)
{
    if ((flags & 3) == 1) {
        struct file *file = fd(p, descriptor);
        const struct native_fb *fb = native_framebuffer();
        if (!file || file->volume != VFS_DEV || file->inode != 4 || !fb)
            return -ENODEV;
        if (p->space.fb_access || address || length != fb->size ||
            (offset_pages && (!fb->shadow || offset_pages != fb->size / NATIVE_PAGE || !desktop_is_server(p))) ||
            flags != 1 || (protection != 1 && protection != 3))
            return -EINVAL;
        if ((file->flags & 3) == 1 || (protection == 3 && (file->flags & 3) != 2))
            return -EACCES;
        p->space.fb_access = protection | (offset_pages ? NATIVE_FB_SHADOW : 0);
        return p->space.base + p->space.capacity;
    }
    if (!length || length > p->space.size || (protection & ~3u) ||
        descriptor != UINT32_MAX || offset_pages)
        return -EINVAL;
    /* musl installs a PROT_NONE guard inside the area reserved by brk. */
    if (flags == 0x32 && !protection && address >= p->heap_start &&
        address < p->brk && length <= p->brk - address) {
        int error = protect_pages(p, address, length, 0);
        return error ? error : (int)address;
    }
    if (address || flags != 0x22)
        return -EINVAL;
    unsigned count = (length + NATIVE_PAGE - 1) / NATIVE_PAGE;
    unsigned first = page_after_brk(p);
    unsigned end = (p->mmap_end - p->space.base) / NATIVE_PAGE;
    unsigned free = 0;
    for (unsigned slot = end; slot > first;) {
        --slot;
        free = p->space.access[slot] ? 0 : free + 1;
        if (free == count) {
            for (unsigned i = 0; i < count; ++i)
                map(p, slot + i, page_permissions(protection));
            return p->space.base + slot * NATIVE_PAGE;
        }
    }
    return -ENOMEM;
}

int unmap_pages(struct process *p, uint32_t address, uint32_t length)
{
    if (p->space.fb_access && address == p->space.base + p->space.capacity) {
        if (length != native_framebuffer()->size)
            return -EINVAL;
        p->space.fb_access = 0;
        return 0;
    }
    if (address < p->space.base + page_after_brk(p) * NATIVE_PAGE || address >= p->mmap_end || address % NATIVE_PAGE ||
        !length || length > p->mmap_end - address)
        return -EINVAL;
    for (unsigned off = 0; off < length; off += NATIVE_PAGE)
        native_page(&p->space, (address - p->space.base + off) / NATIVE_PAGE, 0);
    return 0;
}
