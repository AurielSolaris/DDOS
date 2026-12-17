#include "bytes.h"
#include "ext2.h"
#include "kernel/exec/image.h"
#include "kernel/io/devices.h"
#include "kernel/io/files.h"
#include "kernel/memory_ops.h"
#include "kernel/mm/user_memory.h"

struct exec_stack {
    uint8_t bytes[768];
    uint32_t cursor;
};

static bool add_exec_string(struct exec_stack *stack, const char *text,
                            uint32_t *address)
{
    unsigned size = 1;
    while (text[size - 1])
        ++size;
    if (size > stack->cursor)
        return false;
    stack->cursor -= size;
    copy(stack->bytes + stack->cursor, (const uint8_t *)text, size);
    *address = stack->cursor;
    return true;
}

static int exec_vector(struct process *p, struct exec_stack *stack, uint32_t vector,
                       const char *fallback, uint32_t *list, unsigned limit, unsigned *count)
{
    *count = 0;
    if (!vector) {
        if (!add_exec_string(stack, fallback, list))
            return -EINVAL;
        *count = 1;
        return 0;
    }
    for (unsigned i = 0; i <= limit; ++i) {
        const uint8_t *slot = task_user_span(p, vector + i * 4, 4, false);
        if (!slot)
            return -EFAULT;
        uint32_t address = read32(slot);
        if (!address)
            return 0;
        if (i == limit)
            return -EINVAL;
        char text[256];
        int result = copy_path(p, address, text);
        if (result && result != -ENOENT)
            return result;
        if (!add_exec_string(stack, text, &list[i]))
            return -EINVAL;
        ++*count;
    }
    return -EINVAL;
}

int exec_image(struct process *p, const char *path, uint32_t argv, uint32_t envp,
                      const char *const *arguments)
{
    struct vfs_path route = native_path(path, p->cwd_volume);
    struct ext2_inode info;
    int error = path_info(p, route, &info);
    if (error)
        return error;
    if (!vfs_ext2(route.volume) || !(info.mode & 0111))
        return -EACCES;
    struct exec_stack stack;
    stack.cursor = sizeof(stack.bytes);
    uint32_t args[NATIVE_ARG_MAX + 1], env[8];
    unsigned argc, envc;
    error = exec_vector(p, &stack, argv, path, args, NATIVE_ARG_MAX, &argc);
    if (!error && arguments) {
        while (*arguments) {
            if (argc >= NATIVE_ARG_MAX || !add_exec_string(&stack, *arguments++, &args[argc]))
                return -EINVAL;
            ++argc;
        }
    }
    if (!error)
        error = exec_vector(p, &stack, envp, "PATH=/bin", env, 8, &envc);
    if (error)
        return error;
    if (info.kind != EXT2_REGULAR || !info.size)
        return -ENOEXEC;
    const uint8_t *first;
    unsigned length;
    if (ext2_read_chunk(&info, 0, &first, &length) != EXT2_OK)
        return -EIO;
    if (length >= 2 && first[0] == '#' && first[1] == '!') {
        char interpreter[128];
        unsigned i = 2, n = 0;
        while (i < length && (first[i] == ' ' || first[i] == 9))
            ++i;
        while (i < length && first[i] > ' ' && n < sizeof(interpreter) - 1)
            interpreter[n++] = first[i++];
        while (i < length && (first[i] == ' ' || first[i] == 9 || first[i] == 13))
            ++i;
        if (!n || i == length || interpreter[0] != '/' || first[i] != '\n')
            return -ENOEXEC;
        interpreter[n] = 0;
        uint32_t script, command;
        if (!add_exec_string(&stack, interpreter, &command) ||
            !add_exec_string(&stack, path, &script))
            return -EINVAL;
        for (unsigned j = argc; j > 1; --j)
            args[j] = args[j - 1];
        argc = argc ? argc + 1 : 2;
        args[0] = command;
        args[1] = script;
        route = vfs_resolve(interpreter, p->cwd_volume, true);
        error = path_info(p, route, &info);
        if (error)
            return error;
        if (!(info.mode & 0111))
            return -EACCES;
    }
    unsigned words = 1 + argc + 1 + envc + 1 + 10;
    if (stack.cursor < words * 4)
        return -EINVAL;
    unsigned begin = (stack.cursor - words * 4) & ~15u;

    const char *basename = path;
    for (const char *c = path; *c; ++c) {
        if (*c == '/' || *c == 92)
            basename = c + 1;
    }
    struct native_elf elf;
    struct native_space *space = &p->space;
    if (!native_load_elf(space, &info, &elf))
        return -ENOEXEC;
    p->can_power = false;
    p->may_doas = false;
    p->dos_runner = false;
    p->dos_memory = 0;
    zero(p->name, sizeof(p->name));
    unsigned pos = 0;
    while (pos + 1 < sizeof(p->name) && basename[pos]) {
        p->name[pos] = basename[pos];
        ++pos;
    }
    p->name[pos] = 0;
    uint32_t strings = space->base + space->size - sizeof(stack.bytes);
    uint8_t *position = stack.bytes + begin;
    write32(position, argc);
    position += 4;
    for (unsigned i = 0; i < argc; ++i, position += 4)
        write32(position, strings + args[i]);
    write32(position, 0);
    position += 4;
    for (unsigned i = 0; i < envc; ++i, position += 4)
        write32(position, strings + env[i]);
    write32(position, 0);
    position += 4;
    const uint32_t aux[] = {3, elf.phdr, 4, 32, 5, elf.phnum, 6, NATIVE_PAGE, 0, 0};
    for (unsigned i = 0; i < sizeof(aux) / sizeof(aux[0]); ++i)
        write32(position + i * 4, aux[i]);
    for (unsigned i = begin + words * 4; i < stack.cursor; ++i)
        stack.bytes[i] = 0;

    for (unsigned i = 0; i < FD_COUNT; ++i) {
        if (p->cloexec & (1u << i))
            close_fd(p, i);
    }
    native_reset_fpu(space);
    space->tls_base = space->tls_limit = 0;
    space->fb_access = 0;
    p->brk = p->heap_start = elf.heap_start;
    p->mmap_end = elf.stack_bottom;
    p->tid_address = 0;
    p->tls_set = false;
    p->in_signal = false;
    for (unsigned i = 0; i < 32; ++i) {
        if (p->actions[i].handler > 1)
            zero(&p->actions[i], sizeof(p->actions[i]));
    }
    uint32_t cs = space->frame.cs, ss = space->frame.ss;
    for (unsigned i = 0; i < sizeof(space->frame); ++i)
        ((volatile uint8_t *)&space->frame)[i] = 0;
    space->frame.cs = cs;
    space->frame.ss = ss;
    space->frame.eip = elf.entry;
    space->frame.esp = strings + begin;
    copy(space->image + space->frame.esp - space->base,
         stack.bytes + begin, sizeof(stack.bytes) - begin);
    return 0;
}
