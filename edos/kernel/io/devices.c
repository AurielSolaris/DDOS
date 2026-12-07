#include "block.h"
#include "bytes.h"
#include "kernel/io/devices.h"
#include "kernel/io/devices_state.h"
#include "kernel/io/files.h"
#include "kernel/memory_ops.h"
#include "kernel/mm/user_memory.h"
#include "kernel/startup/desktop.h"
#include "platform.h"
#include <edos/console_keys.h>
#include <edos/desktop_status.h>

static struct console_state *state;

void console_bind(struct console_state *storage)
{
    state = storage;
}

const char *virtual_name(const char *path)
{
    while (*path == '/')
        ++path;
    return path;
}

unsigned node(const char *path)
{
    /* Linux compatibility aliases for the same DDOS physical drives. */
    if (path[0] == 's' && path[1] == 'd' &&
        path[2] >= 'a' && path[2] < 'a' + VFS_PHYSICAL_DISKS && !path[3])
        return vfs_disk(path[2] - 'a') ? PHYSICAL_DISK_NODE + path[2] - 'a' : 0;
    if (same(path, "null"))
        return 1;
    if (same(path, "zero"))
        return 2;
    if (same(path, "mouse0") && platform_has_mouse())
        return MOUSE_NODE;
    if (same(path, "fb0") && native_framebuffer())
        return 4;
    const char *prefix = "PhysicalDrive", *suffix = path;
    while (*prefix && *prefix == *suffix) {
        ++prefix;
        ++suffix;
    }
    if (!*prefix && *suffix >= '0' && *suffix < '0' + VFS_PHYSICAL_DISKS && !suffix[1])
        return vfs_disk(*suffix - '0') ? PHYSICAL_DISK_NODE + *suffix - '0' : 0;
    return same(path, "console") || same(path, "tty") ? 3 : 0;
}

const struct block_device *physical_disk(const struct file *file)
{
    if (file->volume != VFS_DEV || file->inode < PHYSICAL_DISK_NODE)
        return 0;
    return vfs_disk(file->inode - PHYSICAL_DISK_NODE);
}

struct vfs_path native_path(const char *path, enum volume current)
{
    static const char *const names[] = {"PhysicalDrive0", "PhysicalDrive1", "PhysicalDrive2"};
    int disk = vfs_physical_disk(path);
    if (disk >= 0)
        return (struct vfs_path){VFS_DEV, names[disk]};
    return vfs_resolve(path, current, true);
}

int disk_io(struct file *file, const struct block_device *disk,
                   uint8_t *target, const uint8_t *source, unsigned size)
{
    uint64_t end = (uint64_t)disk->sectors * BLOCK_SECTOR_BYTES;
    if (!size)
        return 0;
    if (file->position >= end)
        return source ? -ENOSPC : 0;
    if (size > end - file->position)
        size = end - file->position;
    unsigned done = 0;
    while (done < size) {
        uint32_t lba = file->position / BLOCK_SECTOR_BYTES;
        unsigned offset = file->position % BLOCK_SECTOR_BYTES;
        unsigned sectors = offset ? 0 : (size - done) / BLOCK_SECTOR_BYTES;
        if (sectors > disk->batch_sectors)
            sectors = disk->batch_sectors;
        if (sectors) {
            bool ok = source ? block_write(disk, lba, sectors, source + done) :
                               block_read(disk, lba, sectors, target + done);
            if (!ok)
                return done ? (int)done : -EIO;
            unsigned bytes = sectors * BLOCK_SECTOR_BYTES;
            file->position += bytes;
            done += bytes;
            continue;
        }
        unsigned chunk = BLOCK_SECTOR_BYTES - offset;
        if (chunk > size - done)
            chunk = size - done;
        uint8_t sector[BLOCK_SECTOR_BYTES];
        if (!block_read(disk, lba, 1, sector))
            return done ? (int)done : -EIO;
        if (source) {
            copy(sector + offset, source + done, chunk);
            if (!block_write(disk, lba, 1, sector))
                return done ? (int)done : -EIO;
        } else {
            copy(target + done, sector + offset, chunk);
        }
        file->position += chunk;
        done += chunk;
    }
    return done;
}

unsigned console_key(void)
{
    while (!state->key) {
        unsigned scan = platform_try_getc();
        if (!scan)
            return 0;
        state->key = scan & 0xff;
        if (!state->key) {
            unsigned code = scan >> 8;
            if (code >= 0x3b && code <= 0x44) {
                state->key = DDOS_KEY_F1 + code - 0x3b;
                continue;
            }
            switch (code) {
            case 0x48: state->key = DDOS_KEY_UP; break;
            case 0x50: state->key = DDOS_KEY_DOWN; break;
            case 0x49: state->key = DDOS_KEY_PAGE_UP; break;
            case 0x51: state->key = DDOS_KEY_PAGE_DOWN; break;
            case 0x4b: state->key = DDOS_KEY_LEFT; break;
            case 0x4d: state->key = DDOS_KEY_RIGHT; break;
            case 0x47: state->key = DDOS_KEY_HOME; break;
            case 0x4f: state->key = DDOS_KEY_END; break;
            case 0x53: state->key = DDOS_KEY_DELETE; break;
            }
        }
    }
    return state->key;
}

static void console_dimensions(unsigned *rows, unsigned *cols)
{
    const struct native_fb *fb = native_framebuffer();
    *rows = fb ? fb->height / 16 : 25;
    *cols = fb ? fb->width / 8 : 80;
}

void console_output(unsigned ch)
{
    if (state->console_escape == 1) {
        state->console_escape = ch == '[' ? 2 : 0;
        state->console_row = state->console_col = 0;
        if (state->console_escape)
            return;
    } else if (state->console_escape) {
        if (ch >= '0' && ch <= '9') {
            uint16_t *value = state->console_escape == 2 ?
                &state->console_row : &state->console_col;
            if (*value < 1000)
                *value = *value * 10 + ch - '0';
            return;
        }
        if (ch == ';' && state->console_escape == 2) {
            state->console_escape = 3;
            return;
        }
        unsigned row = state->console_row, col = state->console_col;
        state->console_escape = 0;
        switch (ch) {
        case 'H': {
            unsigned rows, cols;
            console_dimensions(&rows, &cols);
            if (row <= rows && col <= cols)
                platform_cursor(row ? row - 1 : 0, col ? col - 1 : 0);
            break;
        }
        case 'J':
            if (row == 2)
                platform_clear();
            break;
        case 'K': platform_erase_line(); break;
        case 'm': state->console_reverse = row == 7 || row == 1; break;
        }
        return;
    }
    if (ch == 27) {
        state->console_escape = 1;
        return;
    }
    if (ch == '\n' && !state->console_cr &&
        (read32(state->console_mode + 4) & 5) == 5)
        platform_putc('\r');
    platform_putc(ch | (state->console_reverse ? PLATFORM_REVERSE : 0));
    state->console_cr = ch == '\r';
}

static int console_ioctl(struct process *p, const struct native_frame *r)
{
    if (r->ecx == 0x5413) { /* TIOCGWINSZ */
        uint8_t *out = task_user_span(p, r->edx, 8, true);
        if (!out)
            return -EFAULT;
        const struct native_fb *fb = native_framebuffer();
        unsigned rows, cols;
        console_dimensions(&rows, &cols);
        write16(out, rows);
        write16(out + 2, cols);
        write16(out + 4, fb ? fb->width : 0);
        write16(out + 6, fb ? fb->height : 0);
        return 0;
    }
    /* i386 kernel termios. The native console already delivers individual keys. */
    if (r->ecx >= 0x5401 && r->ecx <= 0x5404) {
        bool get = r->ecx == 0x5401;
        uint8_t *mode = task_user_span(p, r->edx, sizeof(state->console_mode), get);
        if (!mode)
            return -EFAULT;
        if (get)
            copy(mode, state->console_mode, sizeof(state->console_mode));
        else
            copy(state->console_mode, mode, sizeof(state->console_mode));
        return 0;
    }
    return -ENOTTY;
}

static int disk_ioctl(struct process *p, const struct native_frame *r,
                      const struct block_device *disk)
{
    unsigned size;
    uint64_t value;
    switch (r->ecx) {
    case 0x7405c: /* IOCTL_DISK_GET_LENGTH_INFO */
    case 0x80041272: /* BLKGETSIZE64 uses sizeof(size_t) in its request code. */
        size = 8;
        value = (uint64_t)disk->sectors * BLOCK_SECTOR_BYTES;
        break;
    case 0x1260: /* BLKGETSIZE */
        size = 4;
        value = disk->sectors;
        break;
    case 0x1268: /* BLKSSZGET */
    case 0x127b: /* BLKPBSZGET */
        size = 4;
        value = BLOCK_SECTOR_BYTES;
        break;
    default:
        return -ENOTTY;
    }
    uint8_t *out = task_user_span(p, r->edx, size, true);
    if (!out)
        return -EFAULT;
    write32(out, value);
    if (size == 8)
        write32(out + 4, value >> 32);
    return 0;
}

int device_ioctl(struct process *p, const struct native_frame *r)
{
    struct file *file = fd(p, r->ebx);
    if (!file)
        return -EBADF;
    const struct block_device *disk = physical_disk(file);
    if (disk)
        return disk_ioctl(p, r, disk);
    if (file->volume == VFS_DEV && file->inode == 3)
        return console_ioctl(p, r);
    const struct native_fb *fb = native_framebuffer();
    if (file->volume != VFS_DEV || file->inode != 4 || !fb)
        return -ENOTTY;
    if (r->ecx == DDOS_FB_PRESENT) {
        if (!desktop_is_server(p) || !(p->space.fb_access & NATIVE_FB_SHADOW))
            return -EACCES;
        const uint8_t *area = task_user_span(p, r->edx, 16, false);
        if (!area)
            return -EFAULT;
        unsigned x = read32(area), y = read32(area + 4);
        unsigned width = read32(area + 8), height = read32(area + 12);
        if (x >= fb->width || y >= fb->height || !width || !height ||
            width > fb->width - x || height > fb->height - y)
            return -EINVAL;
        native_fb_present(x, y, width, height,
                          width >= 16 && desktop_uses_sse2());
        return 0;
    }
    unsigned size = r->ecx == 0x4600 ? 160 : r->ecx == 0x4602 ? 68 : 0;
    if (!size)
        return -ENOTTY;
    uint8_t *out = task_user_span(p, r->edx, size, true);
    if (!out)
        return -EFAULT;
    zero(out, size);
    if (r->ecx == 0x4602) {
        copy(out, (const uint8_t *)"DDOS GOP", 8);
        write32(out + 20, fb->size);
        write32(out + 32, 2); /* FB_VISUAL_TRUECOLOR */
        write32(out + 44, fb->stride * 4);
    } else {
        write32(out, fb->width);
        write32(out + 4, fb->height);
        write32(out + 8, fb->width);
        write32(out + 12, fb->height);
        write32(out + 24, 32);
        write32(out + 32, fb->red);
        write32(out + 36, 8);
        write32(out + 44, 8);
        write32(out + 48, 8);
        write32(out + 56, fb->blue);
        write32(out + 60, 8);
        write32(out + 88, UINT32_MAX);
        write32(out + 92, UINT32_MAX);
    }
    return 0;
}

void console_prepare(void)
{
    write32(state->console_mode, 0x100); /* ICRNL */
    write32(state->console_mode + 4, 5); /* OPOST | ONLCR */
    write32(state->console_mode + 8, 0x30); /* CS8 */
    state->console_mode[23] = 1; /* VMIN */
}

void console_discard_key(void)
{
    state->key = 0;
}

unsigned console_take_key(unsigned key)
{
    console_discard_key();
    return key == '\r' && (read32(state->console_mode) & 0x100) ? '\n' : key;
}
