#include "native.h"

#include "bytes.h"
#include "block.h"
#include "console_keys.h"
#include "console.h"
#include "desktop_status.h"
#include "doas.h"
#include "dos.h"
#include "ext2.h"
#include "vfs.h"
#include "x86_domains.h"
#include "platform.h"
#include "process_status.h"

enum {
    ENOENT = 2, EIO = 5, ENOEXEC = 8, EBADF = 9, ENOMEM = 12, EACCES = 13, EFAULT = 14,
    EBUSY = 16, EXDEV = 18, ENOTEMPTY = 39,
    EEXIST = 17, ENODEV = 19, ENOTDIR = 20, EISDIR = 21, EINVAL = 22, EMFILE = 24,
    ENOSPC = 28, ESPIPE = 29, EROFS = 30, ENAMETOOLONG = 36, ENOSYS = 38,
    EINTR = 4, ESRCH = 3, ECHILD = 10, EAGAIN = 11, EPIPE = 32, ENOTTY = 25, ERANGE = 34,
    AT_FDCWD = -100, FD_COUNT = 16, FILE_COUNT = 64, TASKS = DDOS_X86_NATIVE_TASKS,
    O_CREAT = 0x40, O_EXCL = 0x80, O_TRUNC = 0x200, O_APPEND = 0x400,
    EAFNOSUPPORT = 97, EADDRINUSE = 98, ENOTCONN = 107, ECONNREFUSED = 111,
    BLOCKED = -4096, RESUMED = -4097, PIPE_COUNT = 16, PIPE_BYTES = 4096,
    POLLIN = 1, POLLOUT = 4, POLLERR = 8, POLLHUP = 16, POLLNVAL = 32,
    SIGCHLD = 17, SIGCONT = 18, SIGKILL = 9, SIGSTOP = 19, SIGPIPE = 13,
    SA_RESTORER = 0x04000000, SA_RESTART = 0x10000000,
    MOUSE_NODE = 5, PHYSICAL_DISK_NODE = 6,
    O_NONBLOCK = 0x800, O_NOCTTY = 0x100, O_LARGEFILE = 0x8000, O_CLOEXEC = 0x80000,
    O_DIRECTORY = 0x10000, O_NOFOLLOW = 0x20000,
    FILE_LOCK_SHARED = 1u << 29, FILE_LOCK_EXCLUSIVE = 1u << 30,
};

enum console_role { CONSOLE_NORMAL, CONSOLE_DOAS, CONSOLE_DOS };

enum task_state { FREE, RUNNABLE, WAIT_CHILD, WAIT_IO, WAIT_DESKTOP, ZOMBIE };

struct file {
    uint32_t inode;
    uint64_t position;
    uint32_t flags;
    enum volume volume;
    unsigned refs;
};

struct signal_action {
    uint32_t handler, flags, restorer, mask[2];
};

struct process {
    char name[20];
    bool can_power, desktop_member, may_doas, dos_runner;
    uint32_t dos_memory;
    unsigned disk_grant;
    struct native_space space;
    uint32_t cwd, brk, heap_start, mmap_end, tid_address;
    uint32_t pid, parent, group, session, status;
    uint32_t cpu_millis;
    struct signal_action actions[32];
    uint32_t pending, mask[2], saved_mask[2];
    struct native_frame saved_frame;
    _Alignas(16) uint8_t saved_fpu[512];
    bool in_signal;
    enum volume cwd_volume;
    enum task_state state;
    uint32_t cloexec, deadline;
    bool deadline_set;
    bool tls_set;
    uint8_t files[FD_COUNT];
};

struct pipe_queue {
    unsigned start, size;
    uint8_t bytes[PIPE_BYTES];
};
struct pipe {
    struct pipe_queue input[2];
    char name[32];
    uint8_t ends[2];
    bool connected;
};

struct local_socket {
    char name[64];
    uint8_t accepted[PIPE_COUNT];
    unsigned count, backlog;
    bool live;
};

struct native_runtime {
    struct process tasks[TASKS];
    struct file files[FILE_COUNT];
    uint32_t next_pid, now, installed_kib, busy_millis;
    uint8_t key, ui_scale;
    struct process *desktop_server, *desktop_manager, *desktop_owner;
    bool launch_manager, init, console_cr, console_reverse;
    uint8_t console_escape;
    uint16_t console_row, console_col;
    uint8_t console_mode[36];
    struct pipe pipes[PIPE_COUNT];
    struct local_socket sockets[PIPE_COUNT];
    char tmp_name[32];
    char ui_font[DDOS_FONT_PATH];
    struct ddos_graphics_status graphics;
    uint8_t tmp_data[256];
    unsigned tmp_size;
};

_Static_assert(sizeof(struct native_runtime) <= DDOS_X86_NATIVE_METADATA_PAGES * NATIVE_PAGE,
               "runtime metadata exceeds the firmware reservation");

_Static_assert(TASKS <= DDOS_STATUS_TASKS, "desktop status must fit the task table");
_Static_assert(TASKS <= DDOS_PROCESS_SLOTS, "process status must fit the task table");
static struct native_runtime *runtime;

static void zero(void *target, unsigned count)
{
    volatile uint8_t *bytes = target;
    while (count--)
        *bytes++ = 0;
}

static void copy(uint8_t *to, const uint8_t *from, unsigned bytes)
{
    for (unsigned i = 0; i < bytes; ++i)
        to[i] = from[i];
}

static uint8_t *user(struct process *p, uint32_t address, uint32_t size, bool writable)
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

static int fs_error(enum ext2_result result)
{
    switch (result) {
    case EXT2_MISSING: return -ENOENT;
    case EXT2_EXISTS: return -EEXIST;
    case EXT2_FULL: return -ENOSPC;
    case EXT2_READ_ONLY: return -EROFS;
    case EXT2_INVALID: return -EINVAL;
    case EXT2_NOT_EMPTY: return -ENOTEMPTY;
    default: return -EIO;
    }
}

static struct file *fd(struct process *p, uint32_t number)
{
    unsigned slot = number < FD_COUNT ? p->files[number] : 0;
    return slot ? &runtime->files[slot - 1] : 0;
}

static void release_file(struct file *file)
{
    if (--file->refs)
        return;
    if (file->volume == VFS_PIPE) {
        runtime->pipes[file->inode - 1].ends[file->position] = 0;
    } else if (file->volume == VFS_SOCKET) {
        struct local_socket *socket = &runtime->sockets[file->inode - 1];
        for (unsigned i = 0; i < socket->count; ++i) {
            struct file *pending = &runtime->files[socket->accepted[i] - 1];
            --pending->refs;
            runtime->pipes[pending->inode - 1].ends[0] = 0;
        }
        socket->live = false;
    }
}

static void close_fd(struct process *p, unsigned number)
{
    struct file *file = fd(p, number);
    if (file)
        release_file(file);
    p->files[number] = 0;
    p->cloexec &= ~(1u << number);
}

static unsigned available_fd(struct process *p, unsigned start)
{
    while (start < FD_COUNT && p->files[start])
        ++start;
    return start;
}

static unsigned available_file(void)
{
    unsigned slot = 0;
    while (slot < FILE_COUNT && runtime->files[slot].refs)
        ++slot;
    return slot;
}

static int copy_path(struct process *p, uint32_t address, char path[256])
{
    for (unsigned i = 0; i < 256; ++i) {
        const uint8_t *byte = user(p, address + i, 1, false);
        if (!byte)
            return -EFAULT;
        path[i] = *byte;
        if (!path[i])
            return i ? 0 : -ENOENT;
    }
    return -ENAMETOOLONG;
}

static bool same(const char *a, const char *b)
{
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

static const char *virtual_name(const char *path)
{
    while (*path == '/')
        ++path;
    return path;
}

static unsigned node(const char *path)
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

static const struct block_device *physical_disk(const struct file *file)
{
    if (file->volume != VFS_DEV || file->inode < PHYSICAL_DISK_NODE)
        return 0;
    return vfs_disk(file->inode - PHYSICAL_DISK_NODE);
}

static struct vfs_path native_path(const char *path, enum volume current)
{
    static const char *const names[] = {"PhysicalDrive0", "PhysicalDrive1", "PhysicalDrive2"};
    int disk = vfs_physical_disk(path);
    if (disk >= 0)
        return (struct vfs_path){VFS_DEV, names[disk]};
    return vfs_resolve(path, current, true);
}

static int disk_io(struct file *file, const struct block_device *disk,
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

static uint32_t start_dir(struct process *p, enum volume volume)
{
    return volume == p->cwd_volume ? p->cwd : EXT2_ROOT;
}

static struct pipe *free_pipe(void)
{
    for (unsigned i = 0; i < PIPE_COUNT; ++i) {
        struct pipe *pipe = &runtime->pipes[i];
        if (!pipe->ends[0] && !pipe->ends[1]) {
            zero(pipe, sizeof(*pipe));
            return pipe;
        }
    }
    return 0;
}

static int pipe_endpoint(struct process *p, struct pipe *pipe, unsigned end, unsigned flags)
{
    unsigned number = available_fd(p, 0), slot = available_file();
    if (number == FD_COUNT || slot == FILE_COUNT)
        return -EMFILE;
    runtime->files[slot] = (struct file){pipe - runtime->pipes + 1, end,
                                       flags & ~O_CLOEXEC, VFS_PIPE, 1};
    p->files[number] = pipe->ends[end] = slot + 1;
    if (flags & O_CLOEXEC)
        p->cloexec |= 1u << number;
    return number;
}

static int make_pipe(struct process *p, unsigned address, unsigned flags)
{
    if (flags & ~(O_CLOEXEC | O_NONBLOCK))
        return -EINVAL;
    uint8_t *out = user(p, address, 8, true);
    if (!out)
        return -EFAULT;
    struct pipe *pipe = free_pipe();
    if (!pipe)
        return -ENOSPC;
    int read_end = pipe_endpoint(p, pipe, 0, flags);
    if (read_end < 0)
        return read_end;
    int write_end = pipe_endpoint(p, pipe, 1, flags | 1);
    if (write_end < 0) {
        close_fd(p, read_end);
        return write_end;
    }
    pipe->connected = true;
    write32(out, read_end);
    write32(out + 4, write_end);
    return 0;
}

static const char *named_pipe_path(const char *path)
{
    const char prefix[] = "\\\\.\\pipe\\";
    for (unsigned i = 0; i < sizeof(prefix) - 1; ++i) {
        unsigned c = (unsigned char)path[i];
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        if (c != (unsigned char)prefix[i])
            return 0;
    }
    return path + sizeof(prefix) - 1;
}

static int open_named_pipe(struct process *p, const char *name, unsigned flags)
{
    unsigned allowed = 2 | O_NONBLOCK | O_CLOEXEC | O_LARGEFILE | O_CREAT | O_EXCL;
    bool server = flags & O_CREAT;
    if (!*name || (flags & 3) != 2 || (flags & ~allowed) ||
        server != !!(flags & O_EXCL))
        return -EINVAL;
    char key[32];
    unsigned len = 0;
    while (name[len] && len < sizeof(key) - 1) {
        unsigned c = (unsigned char)name[len];
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
            return -EINVAL;
        key[len++] = c;
    }
    if (name[len])
        return -ENAMETOOLONG;
    key[len] = 0;
    for (unsigned i = 0; i < PIPE_COUNT; ++i) {
        struct pipe *pipe = &runtime->pipes[i];
        if ((!pipe->ends[0] && !pipe->ends[1]) || !same(pipe->name, key))
            continue;
        if (server)
            return -EEXIST;
        if (!pipe->ends[0] || pipe->connected)
            return -EAGAIN;
        int result = pipe_endpoint(p, pipe, 1, flags & ~(O_CREAT | O_EXCL));
        if (result >= 0)
            pipe->connected = true;
        return result;
    }
    if (!server)
        return -ENOENT;
    struct pipe *pipe = free_pipe();
    if (!pipe)
        return -ENOSPC;
    copy((uint8_t *)pipe->name, (const uint8_t *)key, len + 1);
    return pipe_endpoint(p, pipe, 0, flags & ~(O_CREAT | O_EXCL));
}

static int read_pipe(const struct file *file, uint8_t *data, unsigned count)
{
    const unsigned end = file->position;
    struct pipe *pipe = &runtime->pipes[file->inode - 1];
    struct pipe_queue *queue = &pipe->input[end];
    if (!queue->size) {
        if (pipe->connected && !pipe->ends[end ^ 1])
            return 0;
        return file->flags & O_NONBLOCK ? -EAGAIN : BLOCKED;
    }
    if (count > queue->size)
        count = queue->size;
    for (unsigned i = 0; i < count; ++i)
        data[i] = queue->bytes[(queue->start + i) % PIPE_BYTES];
    queue->start = (queue->start + count) % PIPE_BYTES;
    queue->size -= count;
    return count;
}

static int write_pipe(struct process *p, const struct file *file, const uint8_t *data, unsigned count)
{
    unsigned peer = file->position ^ 1;
    struct pipe *pipe = &runtime->pipes[file->inode - 1];
    struct pipe_queue *queue = &pipe->input[peer];
    if (!pipe->ends[peer]) {
        if (pipe->connected) {
            p->pending |= 1u << (SIGPIPE - 1);
            return -EPIPE;
        }
        return file->flags & O_NONBLOCK ? -EAGAIN : BLOCKED;
    }
    unsigned room = PIPE_BYTES - queue->size;
    if (!room || (count <= PIPE_BYTES && room < count))
        return file->flags & O_NONBLOCK ? -EAGAIN : BLOCKED;
    if (count > room)
        count = room;
    for (unsigned i = 0; i < count; ++i)
        queue->bytes[(queue->start + queue->size + i) % PIPE_BYTES] = data[i];
    queue->size += count;
    return count;
}

static unsigned console_key(void)
{
    while (!runtime->key) {
        unsigned scan = platform_try_getc();
        if (!scan)
            return 0;
        runtime->key = scan & 0xff;
        if (!runtime->key) {
            unsigned code = scan >> 8;
            if (code >= 0x3b && code <= 0x44) {
                runtime->key = DDOS_KEY_F1 + code - 0x3b;
                continue;
            }
            switch (code) {
            case 0x48: runtime->key = DDOS_KEY_UP; break;
            case 0x50: runtime->key = DDOS_KEY_DOWN; break;
            case 0x49: runtime->key = DDOS_KEY_PAGE_UP; break;
            case 0x51: runtime->key = DDOS_KEY_PAGE_DOWN; break;
            case 0x4b: runtime->key = DDOS_KEY_LEFT; break;
            case 0x4d: runtime->key = DDOS_KEY_RIGHT; break;
            case 0x47: runtime->key = DDOS_KEY_HOME; break;
            case 0x4f: runtime->key = DDOS_KEY_END; break;
            case 0x53: runtime->key = DDOS_KEY_DELETE; break;
            }
        }
    }
    return runtime->key;
}

static int openat(struct process *p, uint32_t dirfd, uint32_t address, uint32_t flags)
{
    if ((int32_t)dirfd != AT_FDCWD)
        return -EBADF;
    if ((flags & 3) == 3 || flags & ~(3u | O_CREAT | O_EXCL | O_TRUNC | O_APPEND | O_NOCTTY | O_LARGEFILE | O_CLOEXEC | O_NONBLOCK | O_DIRECTORY | O_NOFOLLOW))
        return -EINVAL;
    if ((flags & O_DIRECTORY) && (flags & (3 | O_CREAT | O_TRUNC | O_APPEND)))
        return -EINVAL;
    unsigned number_fd = available_fd(p, 0), slot = available_file();
    if (number_fd == FD_COUNT || slot == FILE_COUNT)
        return -EMFILE;

    char path[256];
    int error = copy_path(p, address, path);
    if (error)
        return error;
    const char *name = named_pipe_path(path);
    if (name)
        return open_named_pipe(p, name, flags);
    struct vfs_path route = native_path(path, p->cwd_volume);
    if (!vfs_select(route.volume))
        return -ENODEV;
    uint32_t number;
    if (route.volume == VFS_A || route.volume == VFS_DEV || route.volume == VFS_TMP) {
        const char *name = virtual_name(route.name);
        if (flags & O_DIRECTORY)
            return -ENOTDIR;
        if (!*name)
            return -EISDIR;
        if (route.volume == VFS_A)
            return flags & (3 | O_CREAT | O_TRUNC) ? -EROFS : -ENOENT;
        if (route.volume == VFS_DEV) {
            number = node(name);
            if (!number)
                return -ENOENT;
            if (number >= PHYSICAL_DISK_NODE) {
                if (flags & (O_CREAT | O_TRUNC | O_APPEND))
                    return -EINVAL;
                if (flags & 3) {
                    if (p->dos_runner || p->disk_grant != number ||
                        !vfs_disk_writable(number - PHYSICAL_DISK_NODE))
                        return -EACCES;
                    for (unsigned i = 0; i < FILE_COUNT; ++i) {
                        const struct file *other = &runtime->files[i];
                        if (other->refs && other->volume == VFS_DEV && other->inode == number &&
                            (other->flags & 3))
                            return -EBUSY;
                    }
                }
            }
            if (number == MOUSE_NODE && (flags & 3))
                return -EACCES;
            if ((flags & (O_EXCL | O_CREAT)) == (O_EXCL | O_CREAT))
                return -EEXIST;
        } else {
            unsigned len = 0;
            while (name[len] && name[len] != '/' && len < sizeof(runtime->tmp_name))
                ++len;
            if (len >= sizeof(runtime->tmp_name))
                return -ENAMETOOLONG;
            if (name[len] || same(name, ".") || same(name, ".."))
                return -ENOENT;
            if (same(name, runtime->tmp_name)) {
                if ((flags & (O_EXCL | O_CREAT)) == (O_EXCL | O_CREAT))
                    return -EEXIST;
                if (flags & O_TRUNC)
                    runtime->tmp_size = 0;
            } else {
                if (!(flags & O_CREAT))
                    return -ENOENT;
                if (*runtime->tmp_name)
                    return -ENOSPC;
                for (unsigned i = 0; i <= len; ++i)
                    runtime->tmp_name[i] = name[i];
            }
            number = 1;
        }
    } else {
        struct ext2_inode inode;
        uint32_t start = start_dir(p, route.volume);
        enum ext2_result result = ext2_lookup(start, route.name, &inode);
        if (result == EXT2_MISSING && (flags & O_CREAT)) {
            result = ext2_create(start, route.name, 0, 0, false);
            if (result == EXT2_OK)
                result = ext2_lookup(start, route.name, &inode);
        } else if (result == EXT2_OK && (flags & (O_EXCL | O_CREAT)) == (O_EXCL | O_CREAT)) {
            return -EEXIST;
        }
        if (result != EXT2_OK)
            return fs_error(result);
        if (inode.kind == EXT2_DIRECTORY && (flags & (3 | O_CREAT | O_TRUNC | O_APPEND)))
            return -EISDIR;
        if ((flags & O_DIRECTORY) && inode.kind != EXT2_DIRECTORY)
            return -ENOTDIR;
        if (inode.kind != EXT2_REGULAR && inode.kind != EXT2_DIRECTORY)
            return -EACCES;
        if ((flags & 3) || (flags & O_TRUNC)) {
            if (!ext2_writable())
                return -EROFS;
            if (!(inode.mode & 0222))
                return -EACCES;
            if (flags & O_TRUNC) {
                result = ext2_write_chunk(&inode, 0, 0, 0);
                if (result != EXT2_OK)
                    return fs_error(result);
            }
        }
        number = inode.number;
    }
    runtime->files[slot] = (struct file){number, 0, flags & ~O_CLOEXEC, route.volume, 1};
    p->files[number_fd] = slot + 1;
    if (flags & O_CLOEXEC)
        p->cloexec |= 1u << number_fd;
    return number_fd;
}

static int io_read(struct process *p, uint32_t number, uint32_t address, uint32_t size)
{
    struct file *file = fd(p, number);
    if (!file || (file->flags & 3) == 1)
        return -EBADF;
    uint8_t *target = user(p, address, size, true);
    if (!target)
        return -EFAULT;
    if (!size)
        return 0;
    if (file->volume == VFS_SOCKET)
        return -ENOTCONN;
    if (file->volume == VFS_PIPE)
        return read_pipe(file, target, size);
    if (file->volume == VFS_TMP) {
        unsigned count = file->position < runtime->tmp_size ? runtime->tmp_size - file->position : 0;
        if (count > size)
            count = size;
        if (count)
            copy(target, runtime->tmp_data + file->position, count);
        file->position += count;
        return count;
    }
    const struct block_device *disk = physical_disk(file);
    if (disk)
        return disk_io(file, disk, target, 0, size);
    if (file->volume == VFS_DEV && file->inode != 3) {
        if (file->inode == MOUSE_NODE) {
            if (size < 3)
                return -EINVAL;
            if (platform_mouse_read(target))
                return 3;
            return file->flags & O_NONBLOCK ? -EAGAIN : BLOCKED;
        }
        if (file->inode == 4)
            return -EINVAL;
        if (file->inode == 1)
            return 0;
        for (unsigned i = 0; i < size; ++i)
            target[i] = 0;
        return size;
    }
    if (file->volume == VFS_DEV) {
        unsigned c = console_key();
        if (!c || (runtime->desktop_server && (!p->desktop_member || c == 27)))
            return file->flags & O_NONBLOCK ? -EAGAIN : BLOCKED;
        runtime->key = 0;
        *target = c == '\r' && (read32(runtime->console_mode) & 0x100) ? '\n' : c;
        return 1;
    }
    vfs_select(file->volume);
    struct ext2_inode inode;
    if (!ext2_get_inode(file->inode, &inode))
        return -EIO;
    if (inode.kind == EXT2_DIRECTORY)
        return -EISDIR;
    unsigned done = 0;
    while (done < size) {
        const uint8_t *chunk;
        unsigned bytes;
        enum ext2_result result = ext2_read_chunk(&inode, file->position, &chunk, &bytes);
        if (result != EXT2_OK)
            return done ? (int)done : fs_error(result);
        if (!bytes)
            break;
        if (bytes > size - done)
            bytes = size - done;
        copy(target + done, chunk, bytes);
        done += bytes;
        file->position += bytes;
    }
    return done;
}

static void console_dimensions(unsigned *rows, unsigned *cols)
{
    const struct native_fb *fb = native_framebuffer();
    *rows = fb ? fb->height / 16 : 25;
    *cols = fb ? fb->width / 8 : 80;
}

static void console_output(unsigned ch)
{
    if (runtime->console_escape == 1) {
        runtime->console_escape = ch == '[' ? 2 : 0;
        runtime->console_row = runtime->console_col = 0;
        if (runtime->console_escape)
            return;
    } else if (runtime->console_escape) {
        if (ch >= '0' && ch <= '9') {
            uint16_t *value = runtime->console_escape == 2 ?
                &runtime->console_row : &runtime->console_col;
            if (*value < 1000)
                *value = *value * 10 + ch - '0';
            return;
        }
        if (ch == ';' && runtime->console_escape == 2) {
            runtime->console_escape = 3;
            return;
        }
        unsigned row = runtime->console_row, col = runtime->console_col;
        runtime->console_escape = 0;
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
        case 'm': runtime->console_reverse = row == 7 || row == 1; break;
        }
        return;
    }
    if (ch == 27) {
        runtime->console_escape = 1;
        return;
    }
    if (ch == '\n' && !runtime->console_cr &&
        (read32(runtime->console_mode + 4) & 5) == 5)
        platform_putc('\r');
    platform_putc(ch | (runtime->console_reverse ? PLATFORM_REVERSE : 0));
    runtime->console_cr = ch == '\r';
}

static int io_write(struct process *p, uint32_t number, uint32_t address, uint32_t size)
{
    struct file *file = fd(p, number);
    if (!file || !(file->flags & 3))
        return -EBADF;
    const uint8_t *source = user(p, address, size, false);
    if (!source)
        return -EFAULT;
    if (file->volume == VFS_SOCKET)
        return -ENOTCONN;
    if (file->volume == VFS_PIPE)
        return size ? write_pipe(p, file, source, size) : 0;
    if (file->volume == VFS_TMP) {
        if (!size)
            return 0;
        if (file->flags & O_APPEND)
            file->position = runtime->tmp_size;
        if (file->position >= sizeof(runtime->tmp_data))
            return -ENOSPC;
        if (size > sizeof(runtime->tmp_data) - file->position)
            size = sizeof(runtime->tmp_data) - file->position;
        for (unsigned i = runtime->tmp_size; i < file->position; ++i)
            runtime->tmp_data[i] = 0;
        copy(runtime->tmp_data + file->position, source, size);
        file->position += size;
        if (runtime->tmp_size < file->position)
            runtime->tmp_size = file->position;
        return size;
    }
    const struct block_device *disk = physical_disk(file);
    if (disk) {
        if (p->dos_runner || p->disk_grant != file->inode)
            return -EACCES;
        return disk_io(file, disk, 0, source, size);
    }
    if (file->volume == VFS_DEV) {
        if (file->inode == 4)
            return -EINVAL;
        if (file->inode == 3) {
            for (unsigned i = 0; i < size; ++i)
                console_output(source[i]);
        }
        return size;
    }
    vfs_select(file->volume);
    unsigned done = 0;
    /* Bound synchronous disk work per syscall so other applications get a turn. */
    unsigned budget = file->volume == VFS_E ? 1024 : 4096;
    if (size > budget)
        size = budget;
    while (done < size) {
        struct ext2_inode inode;
        if (!ext2_get_inode(file->inode, &inode))
            return done ? (int)done : -EIO;
        if (file->flags & O_APPEND)
            file->position = inode.size;
        unsigned chunk = 1024 - file->position % 1024;
        if (chunk > size - done)
            chunk = size - done;
        enum ext2_result result = ext2_write_chunk(&inode, file->position, source + done, chunk);
        if (result != EXT2_OK)
            return done ? (int)done : fs_error(result);
        done += chunk;
        file->position += chunk;
    }
    return done;
}

static int seek(struct process *p, const struct native_frame *r)
{
    struct file *file = fd(p, r->ebx);
    if (!file)
        return -EBADF;
    const struct block_device *disk = physical_disk(file);
    if ((!disk && file->volume == VFS_DEV) || file->volume == VFS_PIPE || file->volume == VFS_SOCKET)
        return -ESPIPE;
    uint8_t *result = user(p, r->esi, 8, true);
    if (!result)
        return -EFAULT;
    uint64_t origin = 0;
    if (r->edi == 1) {
        origin = file->position;
    } else if (r->edi == 2) {
        if (disk) {
            origin = (uint64_t)disk->sectors * BLOCK_SECTOR_BYTES;
        } else if (file->volume == VFS_TMP) {
            origin = runtime->tmp_size;
        } else {
            vfs_select(file->volume);
            struct ext2_inode inode;
            if (!ext2_get_inode(file->inode, &inode))
                return -EIO;
            origin = inode.size;
        }
    } else if (r->edi != 0) {
        return -EINVAL;
    }
    uint64_t target = origin + ((uint64_t)r->ecx << 32 | r->edx);
    if (target > (disk ? INT64_MAX : UINT32_MAX))
        return -EINVAL;
    file->position = target;
    write32(result, target);
    write32(result + 4, target >> 32);
    return 0;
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

static uint32_t set_brk(struct process *p, uint32_t requested)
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

static int protect_pages(struct process *p, uint32_t address, unsigned length, unsigned prot)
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

static int mmap2(struct process *p, const struct native_frame *r)
{
    if ((r->esi & 3) == 1) {
        struct file *file = fd(p, r->edi);
        const struct native_fb *fb = native_framebuffer();
        if (!file || file->volume != VFS_DEV || file->inode != 4 || !fb)
            return -ENODEV;
        if (p->space.fb_access || r->ebx || r->ecx != fb->size ||
            (r->ebp && (!fb->shadow || r->ebp != fb->size / NATIVE_PAGE || p != runtime->desktop_server)) ||
            r->esi != 1 || (r->edx != 1 && r->edx != 3))
            return -EINVAL;
        if ((file->flags & 3) == 1 || (r->edx == 3 && (file->flags & 3) != 2))
            return -EACCES;
        p->space.fb_access = r->edx | (r->ebp ? NATIVE_FB_SHADOW : 0);
        return p->space.base + p->space.capacity;
    }
    if (!r->ecx || r->ecx > p->space.size || (r->edx & ~3u) ||
        r->edi != UINT32_MAX || r->ebp)
        return -EINVAL;
    /* musl installs a PROT_NONE guard inside the area reserved by brk. */
    if (r->esi == 0x32 && !r->edx && r->ebx >= p->heap_start &&
        r->ebx < p->brk && r->ecx <= p->brk - r->ebx) {
        int error = protect_pages(p, r->ebx, r->ecx, 0);
        return error ? error : (int)r->ebx;
    }
    if (r->ebx || r->esi != 0x22)
        return -EINVAL;
    unsigned count = (r->ecx + NATIVE_PAGE - 1) / NATIVE_PAGE;
    unsigned first = page_after_brk(p);
    unsigned end = (p->mmap_end - p->space.base) / NATIVE_PAGE;
    unsigned free = 0;
    for (unsigned slot = end; slot > first;) {
        --slot;
        free = p->space.access[slot] ? 0 : free + 1;
        if (free == count) {
            for (unsigned i = 0; i < count; ++i)
                map(p, slot + i, page_permissions(r->edx));
            return p->space.base + slot * NATIVE_PAGE;
        }
    }
    return -ENOMEM;
}

static int path_info(struct process *p, struct vfs_path route, struct ext2_inode *info)
{
    if (!vfs_select(route.volume))
        return -ENODEV;
    if (vfs_ext2(route.volume)) {
        enum ext2_result result = ext2_lookup(start_dir(p, route.volume), route.name, info);
        return result == EXT2_OK ? 0 : fs_error(result);
    }
    const char *name = virtual_name(route.name);
    info->size = 0;
    info->number = 1;
    if (!*name || same(name, ".")) {
        info->kind = EXT2_DIRECTORY;
        info->mode = 0040755;
        return 0;
    }
    if (route.volume == VFS_TMP && same(name, runtime->tmp_name)) {
        info->kind = EXT2_REGULAR;
        info->mode = 0100644;
        info->size = runtime->tmp_size;
        return 0;
    }
    if (route.volume == VFS_DEV && node(name)) {
        info->kind = 0020000;
        info->number = node(name);
        if (info->number >= PHYSICAL_DISK_NODE)
            info->kind = 0060000;
        info->mode = info->kind | (info->number == MOUSE_NODE ||
            (info->kind == 0060000 && !vfs_disk_writable(info->number - PHYSICAL_DISK_NODE))
            ? 0444 : 0666);
        return 0;
    }
    return -ENOENT;
}

static int current_directory(struct process *p, uint32_t address, uint32_t size)
{
    char path[256], name[256];
    unsigned start = sizeof(path) - 1;
    path[start] = 0;
    enum volume volume = p->cwd_volume;
    if (volume == VFS_DEV || volume == VFS_TMP) {
        start -= 4;
        copy((uint8_t *)path + start, (const uint8_t *)(volume == VFS_DEV ? "/dev" : "/tmp"), 4);
    } else {
        if (!vfs_ext2(volume) || !vfs_select(volume))
            return -ENOENT;
        uint32_t directory = p->cwd;
        while (directory != EXT2_ROOT) {
            struct ext2_inode parent, entry;
            if (ext2_lookup(directory, "..", &parent) != EXT2_OK || parent.number == directory)
                return -ENOENT;
            uint32_t position = 0;
            do {
                if (ext2_next(&parent, &position, name, &entry) != EXT2_OK)
                    return -ENOENT;
            } while (entry.number != directory || same(name, ".") || same(name, ".."));
            unsigned length = 0;
            while (name[length])
                ++length;
            if (length + 1 > start)
                return -ENAMETOOLONG;
            start -= length;
            copy((uint8_t *)path + start, (const uint8_t *)name, length);
            path[--start] = '/';
            directory = parent.number;
        }
        if (!path[start])
            path[--start] = '/';
        if (vfs_resolve(path + start, volume, true).volume != volume) {
            if (start < 3)
                return -ENAMETOOLONG;
            path[--start] = ':';
            path[--start] = 'A' + volume;
            path[--start] = '/';
        }
    }
    unsigned length = sizeof(path) - start;
    if (!size)
        return -EINVAL;
    if (length > size)
        return -ERANGE;
    uint8_t *out = user(p, address, length, true);
    if (!out)
        return -EFAULT;
    copy(out, (const uint8_t *)path + start, length);
    return length;
}

static int store_stat(struct process *p, uint32_t address, enum volume volume,
                      const struct ext2_inode *info)
{
    /* Linux i386 stat64, with 64-bit fields aligned to four bytes. */
    uint8_t *result = user(p, address, 96, true);
    if (!result)
        return -EFAULT;
    for (unsigned i = 0; i < 96; ++i)
        result[i] = 0;
    write32(result, volume + 1);
    write32(result + 12, info->number);
    write32(result + 16, info->mode);
    write32(result + 20, info->kind == EXT2_DIRECTORY ? 2 : 1);
    if (info->kind == 0060000)
        write32(result + 32, 0xf000 | (info->number - PHYSICAL_DISK_NODE));
    write32(result + 44, info->size);
    write32(result + 52, 1024);
    write32(result + 56, (info->size + 511) / 512);
    write32(result + 88, info->number);
    return 0;
}

static int make_directory(struct process *p, const struct native_frame *r)
{
    bool at = r->eax == 296;
    if (at && (int32_t)r->ebx != AT_FDCWD)
        return -EBADF;
    char name[256];
    int error = copy_path(p, at ? r->ecx : r->ebx, name);
    if (error)
        return error;
    struct vfs_path route = vfs_resolve(name, p->cwd_volume, true);
    if (!vfs_select(route.volume))
        return -ENODEV;
    if (route.volume == VFS_TMP || route.volume == VFS_DEV)
        return *virtual_name(route.name) ? -EROFS : -EEXIST;
    if (route.volume == VFS_A)
        return -EROFS;
    enum ext2_result result = ext2_create(start_dir(p, route.volume), route.name, 0, 0, true);
    return result == EXT2_OK ? 0 : fs_error(result);
}

static int directory_entries(struct process *p, uint32_t number, uint32_t dest, uint32_t length)
{
    struct file *file = fd(p, number);
    if (!file)
        return -EBADF;
    uint8_t *output = user(p, dest, length, true);
    if (!output)
        return -EFAULT;
    if (!vfs_ext2(file->volume) || !vfs_select(file->volume))
        return -ENOTDIR;
    struct ext2_inode dir;
    if (!ext2_get_inode(file->inode, &dir))
        return -EIO;
    if (dir.kind != EXT2_DIRECTORY)
        return -ENOTDIR;
    unsigned written = 0;
    for (;;) {
        uint32_t next = file->position;
        struct ext2_inode item;
        char name[256];
        enum ext2_result result = ext2_next(&dir, &next, name, &item);
        if (result == EXT2_MISSING)
            return written;
        if (result != EXT2_OK)
            return written ? (int)written : fs_error(result);
        unsigned bytes = 0;
        while (name[bytes])
            ++bytes;
        unsigned record = (20 + bytes + 7) & ~7u;
        if (record > length - written)
            return written ? (int)written : -EINVAL;
        uint8_t *entry = output + written;
        zero(entry, record);
        write32(entry, item.number);
        write32(entry + 8, next);
        write16(entry + 16, record);
        entry[18] = item.kind >> 12;
        copy(entry + 19, (const uint8_t *)name, bytes);
        file->position = next;
        written += record;
    }
}

static int change_entry(struct process *p, const struct native_frame *r)
{
    unsigned call = r->eax;
    bool rename = call == 38 || call == 302 || call == 353;
    bool at = call == 301 || call == 302 || call == 353;
    bool directory = call == 40 || (call == 301 && r->edx == 0x200);
    if (at && ((int32_t)r->ebx != AT_FDCWD || (rename && (int32_t)r->edx != AT_FDCWD)))
        return -EBADF;
    if ((call == 301 && (r->edx & ~0x200u)) || (call == 353 && (r->edi & ~1u)))
        return -EINVAL;
    char name[256];
    int error = copy_path(p, at ? r->ecx : r->ebx, name);
    if (error)
        return error;
    struct vfs_path src = vfs_resolve(name, p->cwd_volume, true);
    if (!vfs_select(src.volume))
        return -ENODEV;
    if (!vfs_ext2(src.volume) || !ext2_writable())
        return -EROFS;
    uint32_t start = start_dir(p, src.volume);
    enum ext2_result result;
    if (rename) {
        char path[256];
        error = copy_path(p, at ? r->esi : r->ecx, path);
        if (error)
            return error;
        struct vfs_path dest = vfs_resolve(path, p->cwd_volume, true);
        if (dest.volume != src.volume)
            return -EXDEV;
        result = ext2_rename(start, src.name, start, dest.name);
    } else {
        struct ext2_inode item;
        result = ext2_lookup(start, src.name, &item);
        if (result != EXT2_OK)
            return fs_error(result);
        for (unsigned i = 0; i < FILE_COUNT; ++i) {
            struct file *file = &runtime->files[i];
            if (file->refs && file->volume == src.volume && file->inode == item.number)
                return -EBUSY;
        }
        if (directory) {
            for (unsigned i = 0; i < TASKS; ++i) {
                struct process *task = &runtime->tasks[i];
                if (task->state != FREE && task->state != ZOMBIE &&
                    task->cwd_volume == src.volume && task->cwd == item.number)
                    return -EBUSY;
            }
        }
        result = ext2_remove(start, src.name, directory);
        if (result == EXT2_WRONG_TYPE)
            return directory ? -ENOTDIR : -EISDIR;
    }
    return result == EXT2_OK ? 0 : fs_error(result);
}

static int by_path(struct process *p, struct native_frame *r)
{
    bool stat = r->eax != 12;
    bool at = r->eax == 300;
    if (at && ((int32_t)r->ebx != AT_FDCWD || (r->esi & ~0x100u)))
        return -EINVAL;
    char name[256];
    int error = copy_path(p, at ? r->ecx : r->ebx, name);
    if (error)
        return error;
    struct vfs_path route = native_path(name, p->cwd_volume);
    struct ext2_inode info;
    error = path_info(p, route, &info);
    if (error)
        return error;
    if (stat)
        return store_stat(p, at ? r->edx : r->ecx, route.volume, &info);
    if (info.kind != EXT2_DIRECTORY)
        return -ENOTDIR;
    p->cwd_volume = route.volume;
    p->cwd = info.number;
    return 0;
}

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
                       const char *fallback, uint32_t *list, unsigned *count)
{
    *count = 0;
    if (!vector) {
        if (!add_exec_string(stack, fallback, list))
            return -EINVAL;
        *count = 1;
        return 0;
    }
    for (unsigned i = 0; i <= 8; ++i) {
        const uint8_t *slot = user(p, vector + i * 4, 4, false);
        if (!slot)
            return -EFAULT;
        uint32_t address = read32(slot);
        if (!address)
            return 0;
        if (i == 8)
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

static int duplicate_fd(struct process *p, unsigned from, unsigned to, bool cloexec)
{
    struct file *file = fd(p, from);
    if (!file || to >= FD_COUNT)
        return -EBADF;
    if (from == to)
        return to;
    close_fd(p, to);
    ++file->refs;
    p->files[to] = p->files[from];
    if (cloexec)
        p->cloexec |= 1u << to;
    return to;
}

static int file_control(struct process *p, const struct native_frame *r)
{
    struct file *file = fd(p, r->ebx);
    if (!file)
        return -EBADF;
    unsigned mask = 1u << r->ebx;
    switch (r->ecx) {
    case 0: case 1030: { /* F_DUPFD, F_DUPFD_CLOEXEC */
        if (r->edx >= FD_COUNT)
            return -EINVAL;
        unsigned to = available_fd(p, r->edx);
        return to == FD_COUNT ? -EMFILE : duplicate_fd(p, r->ebx, to, r->ecx == 1030);
    }
    case 1: return !!(p->cloexec & mask);
    case 2:
        p->cloexec = (p->cloexec & ~mask) | ((r->edx & 1) ? mask : 0);
        return 0;
    case 3: return file->flags & (3 | O_APPEND | O_LARGEFILE | O_NONBLOCK);
    case 4: /* F_SETFL */
        file->flags = (file->flags & ~(O_APPEND | O_NONBLOCK)) | (r->edx & (O_APPEND | O_NONBLOCK));
        return 0;
    default: return -EINVAL;
    }
}

static int exec_image(struct process *p, const char *path, uint32_t argv, uint32_t envp,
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
    uint32_t args[10], env[8];
    unsigned argc, envc;
    error = exec_vector(p, &stack, argv, path, args, &argc);
    if (!error && arguments) {
        while (*arguments) {
            if (argc >= 8 || !add_exec_string(&stack, *arguments++, &args[argc]))
                return -EINVAL;
            ++argc;
        }
    }
    if (!error)
        error = exec_vector(p, &stack, envp, "PATH=/bin", env, &envc);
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

static int fork_task(struct process *parent)
{
    if (parent->space.size > NATIVE_PAGES * NATIVE_PAGE)
        return -ENOMEM;
    unsigned slot = 0;
    while (slot < TASKS && runtime->tasks[slot].state != FREE)
        ++slot;
    if (slot == TASKS || runtime->next_pid == 0x7fffffffu)
        return -EAGAIN;
    struct process *child = &runtime->tasks[slot];
    copy((uint8_t *)child, (const uint8_t *)parent, sizeof(*child));
    native_space_init(&child->space, slot, false);
    copy(child->space.image, parent->space.image, parent->space.size);
    child->space.frame.eax = 0;
    child->pid = runtime->next_pid++;
    child->parent = parent->pid;
    child->tid_address = 0;
    child->can_power = false;
    child->may_doas = false;
    child->pending = 0;
    child->cpu_millis = 0;
    child->deadline_set = false;
    for (unsigned i = 0; i < FD_COUNT; ++i) {
        struct file *file = fd(child, i);
        if (file)
            ++file->refs;
    }
    return child->pid;
}

static int wait_child(struct process *parent)
{
    const struct native_frame *r = &parent->space.frame;
    int target = r->ebx;
    /* WUNTRACED is accepted because the runtime has no stopped tasks. */
    if ((target <= 0 && target != -1) || (r->edx & ~3u))
        return -EINVAL;
    uint8_t *status = r->ecx ? user(parent, r->ecx, 4, true) : 0;
    uint8_t *usage = r->esi ? user(parent, r->esi, 72, true) : 0;
    if ((r->ecx && !status) || (r->esi && !usage))
        return -EFAULT;
    bool found = false;
    for (unsigned i = 0; i < TASKS; ++i) {
        struct process *child = &runtime->tasks[i];
        if (child->state == FREE || child->parent != parent->pid ||
            (target != -1 && (uint32_t)target != child->pid))
            continue;
        found = true;
        if (child->state != ZOMBIE)
            continue;
        if (status)
            write32(status, child->status);
        if (usage)
            zero(usage, 72);
        child->state = FREE;
        return child->pid;
    }
    if (!found)
        return -ECHILD;
    if (!(r->edx & 1))
        parent->state = WAIT_CHILD;
    return 0;
}

static void finish_task(struct process *p, unsigned status)
{
    uint8_t *tid = p->tid_address ? user(p, p->tid_address, 4, true) : 0;
    if (tid)
        write32(tid, 0);
    for (unsigned i = 0; i < FD_COUNT; ++i)
        close_fd(p, i);
    p->status = status;
    p->state = ZOMBIE;
    for (unsigned i = 0; i < TASKS; ++i) {
        struct process *other = &runtime->tasks[i];
        if (other->state == FREE)
            continue;
        if (other->parent == p->pid)
            other->parent = runtime->tasks[0].pid;
        if (other->pid == p->parent && other->pid != p->pid) {
            other->pending |= 1u << (SIGCHLD - 1);
            if (other->state == WAIT_CHILD) {
                other->state = RUNNABLE;
                other->space.frame.eax = wait_child(other);
            }
        }
    }
}

static unsigned fd_events(const struct process *p, struct file *file)
{
    if (!file)
        return POLLNVAL;
    unsigned events = (file->flags & 3) != 1 ? POLLIN : 0;
    events |= (file->flags & 3) ? POLLOUT : 0;
    if (file->volume == VFS_DEV && events & POLLIN) {
        if (file->inode == 3 && ((runtime->desktop_server && !p->desktop_member) || !console_key()))
            events &= ~POLLIN;
        if (file->inode == MOUSE_NODE && !platform_mouse_pending())
            events &= ~POLLIN;
    }
    if (file->volume == VFS_SOCKET)
        return runtime->sockets[file->inode - 1].count ? POLLIN : 0;
    if (file->volume == VFS_PIPE) {
        const struct pipe *pipe = &runtime->pipes[file->inode - 1];
        unsigned end = file->position, peer = end ^ 1;
        if (!pipe->input[end].size)
            events &= ~POLLIN;
        if (!pipe->ends[peer] || pipe->input[peer].size == PIPE_BYTES)
            events &= ~POLLOUT;
        if (pipe->connected && !pipe->ends[peer])
            events |= (file->flags & 3) == 1 ? POLLERR : POLLHUP;
    }
    return events;
}

static bool timeout(struct process *p, int32_t millis)
{
    if (millis < 0)
        return false;
    if (!p->deadline_set) {
        p->deadline = runtime->now + millis;
        p->deadline_set = true;
    }
    return (int32_t)(runtime->now - p->deadline) >= 0;
}

static int poll_files(struct process *p, const struct native_frame *r)
{
    if (r->ecx > FD_COUNT)
        return -EINVAL;
    uint8_t *array = user(p, r->ebx, r->ecx * 8, true);
    if (!array)
        return -EFAULT;
    unsigned ready = 0;
    for (unsigned i = 0; i < r->ecx; ++i, array += 8) {
        int32_t number = read32(array);
        unsigned events = read16(array + 4) | POLLERR | POLLHUP | POLLNVAL;
        unsigned active = number < 0 ? 0 : fd_events(p, fd(p, number)) & events;
        write16(array + 6, active);
        ready += !!active;
    }
    return ready || timeout(p, r->edx) ? (int)ready : BLOCKED;
}

static int select_files(struct process *p, const struct native_frame *r)
{
    if (r->ebx > FD_COUNT)
        return -EINVAL;
    uint32_t addresses[] = {r->ecx, r->edx, r->esi};
    unsigned modes[] = {POLLIN | POLLHUP | POLLERR, POLLOUT | POLLERR, 0};
    uint8_t *sets[3];
    uint32_t result[3] = {0};
    int count = 0;
    for (unsigned i = 0; i < 3; ++i) {
        sets[i] = addresses[i] ? user(p, addresses[i], 4, true) : 0;
        if (addresses[i] && !sets[i])
            return -EFAULT;
        unsigned wanted = sets[i] ? read32(sets[i]) : 0;
        for (unsigned number = 0; number < r->ebx; ++number) {
            if (!(wanted & (1u << number)))
                continue;
            unsigned ready = fd_events(p, fd(p, number));
            if (ready & POLLNVAL)
                return -EBADF;
            if (ready & modes[i]) {
                result[i] |= 1u << number;
                ++count;
            }
        }
    }
    int32_t millis = -1;
    uint8_t *time = r->edi ? user(p, r->edi, 8, true) : 0;
    if (r->edi && !time)
        return -EFAULT;
    if (time) {
        unsigned seconds = read32(time), microseconds = read32(time + 4);
        if (seconds > 2147482 || microseconds >= 1000000)
            return -EINVAL;
        millis = seconds * 1000 + (microseconds + 999) / 1000;
    }
    if (!count && !timeout(p, millis))
        return BLOCKED;
    for (unsigned i = 0; i < 3; ++i) {
        if (sets[i])
            write32(sets[i], result[i]);
    }
    if (time && !count)
        zero(time, 8);
    return count;
}

static int signal_mask(struct process *p, const struct native_frame *r)
{
    if (r->esi != 8 || (r->ecx && r->ebx > 2))
        return -EINVAL;
    const uint8_t *set = r->ecx ? user(p, r->ecx, 8, false) : 0;
    uint8_t *old = r->edx ? user(p, r->edx, 8, true) : 0;
    if ((r->ecx && !set) || (r->edx && !old))
        return -EFAULT;
    uint32_t bits[2];
    if (set) {
        bits[0] = read32(set);
        bits[1] = read32(set + 4);
    }
    for (unsigned i = 0; i < 2; ++i) {
        if (old)
            write32(old + i * 4, p->mask[i]);
        if (set)
            p->mask[i] = r->ebx == 0 ? p->mask[i] | bits[i] :
                         r->ebx == 1 ? p->mask[i] & ~bits[i] : bits[i];
    }
    p->mask[0] &= ~((1u << (SIGKILL - 1)) | (1u << (SIGSTOP - 1)));
    return 0;
}

static int signal_action(struct process *p, const struct native_frame *r)
{
    unsigned number = r->ebx;
    if (r->esi != 8 || !number || number >= 32 ||
        (r->ecx && (number == SIGKILL || number == SIGSTOP)))
        return -EINVAL;
    const uint8_t *set = r->ecx ? user(p, r->ecx, 20, false) : 0;
    uint8_t *old = r->edx ? user(p, r->edx, 20, true) : 0;
    if ((r->ecx && !set) || (r->edx && !old))
        return -EFAULT;
    struct signal_action *action = &p->actions[number];
    struct signal_action next;
    if (set) {
        copy((uint8_t *)&next, set, sizeof(next));
        if (next.flags & ~(SA_RESTORER | SA_RESTART | 1u))
            return -EINVAL;
        if (next.handler > 1 && (!(next.flags & SA_RESTORER) ||
            !user(p, next.handler, 1, false) || !user(p, next.restorer, 1, false)))
            return -EFAULT;
    }
    if (old)
        copy(old, (const uint8_t *)action, sizeof(*action));
    if (set)
        copy((uint8_t *)action, (const uint8_t *)&next, sizeof(next));
    return 0;
}

static int signal_send(struct process *p, int target, unsigned number)
{
    if (number >= 32 || number == SIGSTOP)
        return -EINVAL;
    if (target == INT32_MIN)
        return -ESRCH;
    bool found = false;
    for (unsigned i = 0; i < TASKS; ++i) {
        struct process *other = &runtime->tasks[i];
        if (other->state == FREE || other->state == ZOMBIE)
            continue;
        bool match = target > 0 ? other->pid == (unsigned)target :
                     target == -1 ? other != p && other->pid != 1 :
                     other->group == (target ? (unsigned)-target : p->group);
        if (!match)
            continue;
        found = true;
        if (number)
            other->pending |= 1u << (number - 1);
    }
    return found ? 0 : -ESRCH;
}

static unsigned pending_signal(struct process *p)
{
    uint32_t allowed = p->pending & ~p->mask[0];
    if (allowed & (1u << (SIGKILL - 1)))
        return SIGKILL;
    if (p->in_signal)
        return 0;
    for (unsigned i = 1; i < 32; ++i) {
        uint32_t bit = 1u << (i - 1);
        if (!(allowed & bit))
            continue;
        unsigned handler = p->actions[i].handler;
        if (handler == 1 || (!handler && (i == SIGCHLD || i == SIGCONT || i == 23 || i == 28))) {
            p->pending &= ~bit;
            continue;
        }
        return i;
    }
    return 0;
}

static void deliver_signal(struct process *p, unsigned number)
{
    struct signal_action *action = &p->actions[number];
    uint32_t bit = 1u << (number - 1);
    p->pending &= ~bit;
    if (!action->handler) {
        finish_task(p, number);
        return;
    }
    struct native_frame *frame = &p->space.frame;
    uint32_t stack = ((frame->esp - 8) & ~15u) - 4;
    uint8_t *out = user(p, stack, 8, true);
    if (!out) {
        finish_task(p, 11);
        return;
    }
    copy((uint8_t *)&p->saved_frame, (const uint8_t *)frame, sizeof(*frame));
    copy(p->saved_fpu, p->space.fpu, sizeof(p->saved_fpu));
    for (unsigned i = 0; i < 2; ++i) {
        p->saved_mask[i] = p->mask[i];
        p->mask[i] |= action->mask[i];
    }
    p->mask[0] = (p->mask[0] | bit) &
                 ~((1u << (SIGKILL - 1)) | (1u << (SIGSTOP - 1)));
    p->in_signal = true;
    write32(out, action->restorer);
    write32(out + 4, number);
    frame->esp = stack;
    frame->eip = action->handler;
}

static int signal_return(struct process *p)
{
    if (!p->in_signal)
        return -EINVAL;
    copy((uint8_t *)&p->space.frame, (const uint8_t *)&p->saved_frame, sizeof(p->saved_frame));
    copy(p->space.fpu, p->saved_fpu, sizeof(p->saved_fpu));
    p->mask[0] = p->saved_mask[0];
    p->mask[1] = p->saved_mask[1];
    p->in_signal = false;
    return RESUMED;
}

static int sleep_task(struct process *p, const struct native_frame *r)
{
    bool wide = r->eax == 407;
    uint32_t addr = r->eax == 162 ? r->ebx : r->edx;
    if (r->eax != 162 && (r->ebx > 1 || r->ecx))
        return -EINVAL;
    const uint8_t *req = user(p, addr, wide ? 16 : 8, false);
    if (!req)
        return -EFAULT;
    unsigned seconds = read32(req), nanos = read32(req + (wide ? 8 : 4));
    if (seconds > 2147482 || nanos >= 1000000000 || (wide && read32(req + 4)))
        return -EINVAL;
    return timeout(p, seconds * 1000 + (nanos + 999999) / 1000000) ? 0 : BLOCKED;
}

static int clock_time(struct process *p, const struct native_frame *r)
{
    bool timeval = r->eax == 78;
    if (!timeval && r->ebx > 4)
        return -EINVAL;
    bool cpu_clock = !timeval && (r->ebx == 2 || r->ebx == 3);
    bool realtime = timeval || !r->ebx;
    uint32_t millis = cpu_clock ? p->cpu_millis : runtime->now;
    uint32_t base = realtime ? native_epoch() : 0;
    if (realtime && !base)
        return -EIO;
    bool wide = r->eax == 403;
    if (timeval && !r->ebx)
        return 0;
    uint8_t *time = user(p, timeval ? r->ebx : r->ecx, wide ? 16 : 8, true);
    if (!time)
        return -EFAULT;
    if (wide)
        zero(time, 16);
    uint32_t seconds = base + millis / 1000;
    if (!wide && seconds > INT32_MAX)
        return -75;
    write32(time, seconds);
    write32(time + (wide ? 8 : 4), (millis % 1000) * (timeval ? 1000 : 1000000));
    return 0;
}

static int local_socket_open(struct process *p, unsigned family, unsigned type, unsigned protocol)
{
    if (family != 1 || (type & ~(O_NONBLOCK | O_CLOEXEC)) != 1 || protocol)
        return -EAFNOSUPPORT;
    unsigned number = available_fd(p, 0), slot = available_file(), index = 0;
    while (index < PIPE_COUNT && runtime->sockets[index].live)
        ++index;
    if (number == FD_COUNT || slot == FILE_COUNT || index == PIPE_COUNT)
        return -EMFILE;
    struct local_socket *socket = &runtime->sockets[index];
    zero(socket, sizeof(*socket));
    socket->live = true;
    runtime->files[slot] = (struct file){index + 1, 0, 2 | (type & O_NONBLOCK), VFS_SOCKET, 1};
    p->files[number] = slot + 1;
    if (type & O_CLOEXEC)
        p->cloexec |= 1u << number;
    return number;
}

static int local_address(struct process *p, unsigned address, unsigned length, char name[64])
{
    if (length < 4 || length > 110)
        return -EINVAL;
    const uint8_t *value = user(p, address, length, false);
    if (!value)
        return -EFAULT;
    if (read16(value) != 1)
        return -EAFNOSUPPORT;
    if (value[2] != '/')
        return -EINVAL;
    unsigned size = 0;
    while (size + 2 < length && value[size + 2] && size < 63) {
        name[size] = value[size + 2];
        ++size;
    }
    if (size + 2 < length && value[size + 2])
        return -ENAMETOOLONG;
    name[size] = 0;
    return 0;
}

static int local_socket_call(struct process *p, unsigned op, const uint32_t args[4])
{
    if (op == 1)
        return local_socket_open(p, args[0], args[1], args[2]);
    struct file *file = fd(p, args[0]);
    if (!file)
        return -EBADF;
    if (file->volume != VFS_SOCKET)
        return -EINVAL;
    struct local_socket *socket = &runtime->sockets[file->inode - 1];
    if (op == 4) {
        if (!socket->name[0])
            return -EINVAL;
        socket->backlog = args[1] >= PIPE_COUNT ? PIPE_COUNT : args[1] ? args[1] : 1;
        return 0;
    }
    if (op == 5 || op == 18) {
        unsigned flags = op == 18 ? args[3] : 0;
        if (!socket->backlog || flags & ~(O_NONBLOCK | O_CLOEXEC))
            return -EINVAL;
        uint8_t *size = args[1] ? user(p, args[2], 4, true) : 0;
        if (args[1] && !size)
            return -EFAULT;
        unsigned available = size ? read32(size) : 0;
        unsigned width = available < 2 ? available : 2;
        uint8_t *address = width ? user(p, args[1], width, true) : 0;
        if (width && !address)
            return -EFAULT;
        if (!socket->count)
            return file->flags & O_NONBLOCK ? -EAGAIN : BLOCKED;
        unsigned number = available_fd(p, 0);
        if (number == FD_COUNT)
            return -EMFILE;
        unsigned id = socket->accepted[0];
        --socket->count;
        for (unsigned i = 0; i < socket->count; ++i)
            socket->accepted[i] = socket->accepted[i + 1];
        p->files[number] = id;
        runtime->files[id - 1].flags |= flags & O_NONBLOCK;
        if (flags & O_CLOEXEC)
            p->cloexec |= 1u << number;
        if (width)
            address[0] = 1;
        if (width == 2)
            address[1] = 0;
        if (size)
            write32(size, 2);
        return number;
    }
    if ((op != 2 && op != 3) || socket->name[0])
        return -EINVAL;
    char name[64];
    int err = local_address(p, args[1], args[2], name);
    if (err)
        return err;
    struct local_socket *peer = 0;
    for (unsigned i = 0; i < PIPE_COUNT; ++i) {
        struct local_socket *candidate = &runtime->sockets[i];
        if (candidate->live && same(candidate->name, name)) {
            peer = candidate;
            break;
        }
    }
    if (op == 2) {
        if (peer)
            return -EADDRINUSE;
        for (unsigned i = 0; (socket->name[i] = name[i]); ++i)
            ;
        return 0;
    }
    if (!peer || !peer->backlog)
        return -ECONNREFUSED;
    if (peer->count >= peer->backlog)
        return -EAGAIN;
    unsigned slot = available_file();
    struct pipe *pipe = free_pipe();
    if (!pipe || slot == FILE_COUNT)
        return -ENOSPC;
    unsigned inode = pipe - runtime->pipes + 1;
    runtime->files[slot] = (struct file){inode, 0, 2, VFS_PIPE, 1};
    pipe->ends[0] = slot + 1;
    pipe->ends[1] = p->files[args[0]];
    pipe->connected = true;
    peer->accepted[peer->count++] = slot + 1;
    socket->live = false;
    file->inode = inode;
    file->position = 1;
    file->volume = VFS_PIPE;
    return 0;
}

static int legacy_socket_call(struct process *p, unsigned op, unsigned address)
{
    if (op < 1 || (op > 5 && op != 18))
        return -ENOSYS;
    unsigned count = op == 4 ? 2 : op == 18 ? 4 : 3;
    const uint8_t *input = user(p, address, count * 4, false);
    if (!input)
        return -EFAULT;
    uint32_t args[4];
    for (unsigned i = 0; i < count; ++i)
        args[i] = read32(input + i * 4);
    return local_socket_call(p, op, args);
}

static int console_ioctl(struct process *p, const struct native_frame *r)
{
    if (r->ecx == 0x5413) { /* TIOCGWINSZ */
        uint8_t *out = user(p, r->edx, 8, true);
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
        uint8_t *mode = user(p, r->edx, sizeof(runtime->console_mode), get);
        if (!mode)
            return -EFAULT;
        if (get)
            copy(mode, runtime->console_mode, sizeof(runtime->console_mode));
        else
            copy(runtime->console_mode, mode, sizeof(runtime->console_mode));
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
    uint8_t *out = user(p, r->edx, size, true);
    if (!out)
        return -EFAULT;
    write32(out, value);
    if (size == 8)
        write32(out + 4, value >> 32);
    return 0;
}

static int lock_file(struct process *p, unsigned number, unsigned operation)
{
    struct file *file = fd(p, number);
    if (!file)
        return -EBADF;
    if (!physical_disk(file) && !vfs_ext2(file->volume))
        return -EINVAL;
    unsigned mode = operation & ~4u; /* LOCK_NB */
    unsigned locks = FILE_LOCK_SHARED | FILE_LOCK_EXCLUSIVE;
    if (mode == 8) { /* LOCK_UN */
        file->flags &= ~locks;
        return 0;
    }
    if (mode != 1 && mode != 2)
        return -EINVAL;
    unsigned wanted = mode == 1 ? FILE_LOCK_SHARED : FILE_LOCK_EXCLUSIVE;
    unsigned conflicts = mode == 1 ? FILE_LOCK_EXCLUSIVE : locks;
    for (unsigned i = 0; i < FILE_COUNT; ++i) {
        const struct file *other = &runtime->files[i];
        if (other != file && other->refs && other->volume == file->volume &&
            other->inode == file->inode && (other->flags & conflicts)) {
            if (!(operation & 4))
                file->flags &= ~locks;
            return operation & 4 ? -EAGAIN : BLOCKED;
        }
    }
    file->flags = (file->flags & ~locks) | wanted;
    return 0;
}

static int flush_file(struct process *p, unsigned number)
{
    const struct file *file = fd(p, number);
    if (!file)
        return -EBADF;
    const struct block_device *disk = physical_disk(file);
    if (disk)
        return !(file->flags & 3) || block_flush(disk) ? 0 : -EIO;
    return vfs_ext2(file->volume) || file->volume == VFS_TMP ? 0 : -EINVAL;
}

static int device_ioctl(struct process *p, const struct native_frame *r)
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
        if (p != runtime->desktop_server || !(p->space.fb_access & NATIVE_FB_SHADOW))
            return -EACCES;
        const uint8_t *area = user(p, r->edx, 16, false);
        if (!area)
            return -EFAULT;
        unsigned x = read32(area), y = read32(area + 4);
        unsigned width = read32(area + 8), height = read32(area + 12);
        if (x >= fb->width || y >= fb->height || !width || !height ||
            width > fb->width - x || height > fb->height - y)
            return -EINVAL;
        native_fb_present(x, y, width, height,
                          width >= 16 && runtime->graphics.active_mode == DDOS_RENDER_SSE2);
        return 0;
    }
    unsigned size = r->ecx == 0x4600 ? 160 : r->ecx == 0x4602 ? 68 : 0;
    if (!size)
        return -ENOTTY;
    uint8_t *out = user(p, r->edx, size, true);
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

static unsigned task_capacity_kib(void)
{
    return (TASKS * NATIVE_PAGES + (runtime->desktop_server ? NATIVE_MAX_PAGES - NATIVE_PAGES : 0))
           * (NATIVE_PAGE / 1024);
}

static unsigned task_mapped_kib(const struct process *task)
{
    unsigned mapped = 0;
    for (unsigned page = 0; page < task->space.capacity / NATIVE_PAGE; ++page)
        if (task->space.access[page] & 1)
            mapped += NATIVE_PAGE / 1024;
    return mapped;
}

static int process_status(struct process *caller, uint32_t address)
{
    struct ddos_process_status status;
    uint8_t *output = user(caller, address, sizeof(status), true);
    if (!output)
        return -EFAULT;

    zero(&status, sizeof(status));
    status.uptime_millis = runtime->now;
    status.busy_millis = runtime->busy_millis;
    status.task_capacity_kib = task_capacity_kib();
    for (unsigned i = 0; i < TASKS; ++i) {
        const struct process *task = &runtime->tasks[i];
        if (task->state == FREE)
            continue;
        struct ddos_process_info *info = &status.tasks[status.task_count++];
        info->pid = task->pid;
        info->parent = task->parent;
        info->cpu_millis = task->cpu_millis;
        info->layer = task->space.frame.cs & 3;
        if (task->state != ZOMBIE) {
            info->mapped_kib = task_mapped_kib(task);
            info->reserved_kib = task->space.capacity / 1024;
        }
        info->state = task->state == RUNNABLE ? DDOS_PROCESS_RUNNING :
                      task->state == ZOMBIE ? DDOS_PROCESS_ZOMBIE : DDOS_PROCESS_SLEEPING;
        copy((uint8_t *)info->name, (const uint8_t *)task->name, sizeof(info->name));
        status.mapped_kib += info->mapped_kib;
    }
    copy(output, (const uint8_t *)&status, sizeof(status));
    return 0;
}

static int desktop_status(struct process *caller, uint32_t address)
{
    struct ddos_desktop_status status;
    uint8_t *output = user(caller, address, sizeof(status), true);
    if (!output)
        return -EFAULT;

    zero(&status, sizeof(status));
    status.installed_kib = runtime->installed_kib;
    status.task_capacity_kib = task_capacity_kib();
    status.uptime_seconds = runtime->now / 1000;
    const struct native_fb *fb = native_framebuffer();
    if (fb) {
        status.width = fb->width;
        status.height = fb->height;
    }
    for (unsigned i = 0; i < TASKS; ++i) {
        const struct process *task = &runtime->tasks[i];
        if (task->state == FREE || task->state == ZOMBIE)
            continue;
        struct ddos_desktop_task *info = &status.tasks[status.task_count++];
        info->pid = task->pid;
        copy((uint8_t *)info->name, (const uint8_t *)task->name, sizeof(info->name));
        info->mapped_kib = task_mapped_kib(task);
        status.mapped_kib += info->mapped_kib;
    }
    copy(output, (const uint8_t *)&status, sizeof(status));
    return 0;
}

static int start_desktop(struct process *owner);

static int doas_exec(struct process *p, uint32_t command_address, uint32_t device_address,
                     uint32_t dos_address)
{
    if (!p->may_doas)
        return -EACCES;
    p->may_doas = false;
    char command[256], device[256];
    int result = copy_path(p, command_address, command);
    if (!result)
        result = copy_path(p, device_address, device);
    if (result)
        return result;

    bool dos = same(command, "dos");
    const char *program;
    if (dos)
        program = "B:/bin/dosvm";
    else if (same(command, "cfdisk"))
        program = "B:/bin/cfdisk";
    else if (same(command, "auto-part"))
        program = "B:/bin/auto-part";
    else
        return -EACCES;

    struct vfs_path route = native_path(device, p->cwd_volume);
    unsigned disk_node = route.volume == VFS_DEV ? node(virtual_name(route.name)) : 0;
    if (disk_node < PHYSICAL_DISK_NODE)
        return -ENODEV;
    if (!vfs_disk_writable(disk_node - PHYSICAL_DISK_NODE))
        return -EACCES;

    char dos_program[256];
    if (dos && (result = copy_path(p, dos_address, dos_program)))
        return result;
    const char *const arguments[] = {dos ? dos_program : device, dos ? "" : 0, 0};
    result = exec_image(p, program, 0, 0, arguments);
    if (result)
        return result;
    p->disk_grant = disk_node;
    p->dos_runner = dos;
    if (!dos)
        native_space_elevate(&p->space);
    return 0;
}

static int native_dos_load(struct process *p, const struct native_frame *r)
{
    if (!p->dos_runner || p->dos_memory)
        return -EACCES;
    char program[256], arguments[256];
    int error = copy_path(p, r->ebx, program);
    if (error)
        return error;
    error = copy_path(p, r->ecx, arguments);
    if (error && error != -ENOENT)
        return error;
    uint8_t *memory = user(p, r->edx, DOS_MEMORY_SIZE, true);
    uint8_t *out = user(p, r->esi, sizeof(struct dos_start), true);
    struct dos_start start;
    if (!memory || !out)
        return -EFAULT;
    if (!dos_load(program, arguments, memory, &start))
        return -ENOEXEC;
    copy(out, (const uint8_t *)&start, sizeof(start));
    p->dos_memory = r->edx;
    dos_files_begin(p->cwd);
    return 0;
}

static uint8_t *dos_span(uint8_t *memory, unsigned segment, unsigned offset, unsigned count)
{
    unsigned address = segment * 16u + offset - DOS_MEMORY_BASE;
    if (address >= DOS_MEMORY_SIZE || count > DOS_MEMORY_SIZE - address ||
        count > DOS_MEMORY_SIZE - offset)
        return 0;
    return memory + address;
}

static unsigned dos_disk_call(struct process *p, struct dos_frame *f, uint8_t *memory)
{
    enum { HEADS = 16, TRACK = 63 };
    if (!p->disk_grant || (f->dx & 255) != 0x80)
        return 1;
    unsigned number = p->disk_grant - PHYSICAL_DISK_NODE;
    const struct block_device *disk = vfs_disk(number);
    if (!vfs_disk_writable(number))
        return 3;

    unsigned op = f->ax >> 8;
    unsigned cylinders = disk->sectors / (HEADS * TRACK);
    if (cylinders > 1024)
        cylinders = 1024;
    if (!op)
        return 0;
    if (op == 8) {
        unsigned last = cylinders ? cylinders - 1 : 0;
        f->cx = (last & 255) << 8 | (last >> 2 & 0xc0) | TRACK;
        f->dx = (HEADS - 1) << 8 | 1;
        return 0;
    }
    if (op == 0x41 && f->bx == 0x55aa) {
        f->ax = 0x2100;
        f->bx = 0xaa55;
        f->cx = 1;
        return 0;
    }

    unsigned count, segment, offset;
    uint32_t lba;
    if (op == 2 || op == 3) {
        unsigned cylinder = (f->cx >> 8) | (f->cx & 0xc0) << 2;
        unsigned sector = f->cx & 63, head = f->dx >> 8;
        if (!sector || sector > TRACK || head >= HEADS || cylinder >= cylinders)
            return 4;
        lba = (cylinder * HEADS + head) * TRACK + sector - 1;
        count = f->ax & 255;
        segment = f->es;
        offset = f->bx;
    } else if (op == 0x42 || op == 0x43) {
        const uint8_t *packet = dos_span(memory, f->ds, f->si, 16);
        if (!packet || packet[0] != 16 || packet[1] || read32(packet + 12) ||
            (op == 0x43 && (f->ax & 255)))
            return 1;
        count = read16(packet + 2);
        offset = read16(packet + 4);
        segment = read16(packet + 6);
        lba = read32(packet + 8);
    } else {
        return 1;
    }

    if (!count || count > 127 || lba >= disk->sectors || count > disk->sectors - lba)
        return 4;
    uint8_t *buffer = dos_span(memory, segment, offset, count * BLOCK_SECTOR_BYTES);
    if (!buffer)
        return 9;
    native_space_elevate(&p->space);
    bool write = op == 3 || op == 0x43;
    bool ok = write ? block_write(disk, lba, count, buffer) && block_flush(disk)
                    : block_read(disk, lba, count, buffer);
    return ok ? 0 : 0x20;
}

static int native_dos_call(struct process *p, const struct native_frame *r)
{
    if (!p->dos_runner || !p->dos_memory)
        return -EACCES;
    uint8_t *memory = user(p, p->dos_memory, DOS_MEMORY_SIZE, true);
    uint8_t *registers = user(p, r->ecx, sizeof(struct dos_frame), true);
    if (!memory || !registers)
        return -EFAULT;
    struct dos_frame frame;
    copy((uint8_t *)&frame, registers, sizeof(frame));
    if (r->ebx == 0x21) {
        dos_file_interrupt(&frame, memory);
    } else if (r->ebx == 0x13) {
        bool handshake = (frame.ax >> 8) == 0x41;
        unsigned status = dos_disk_call(p, &frame, memory);
        if (status || !handshake)
            frame.ax = status << 8 | (frame.ax & 255);
        frame.flags = (frame.flags & ~1u) | !!status;
    } else {
        return -EINVAL;
    }
    copy(registers, (const uint8_t *)&frame, sizeof(frame));
    return 0;
}

static int syscall(struct process *p)
{
    struct native_frame *r = &p->space.frame;
    switch (r->eax) {
    case DDOS_DESKTOP_START: return start_desktop(p);
    case DDOS_GET_PROCESS_STATUS: return process_status(p, r->ebx);
    case DDOS_GET_STATUS: return desktop_status(p, r->ebx);
    case DDOS_GET_GRAPHICS: {
        uint8_t *out = user(p, r->ebx, sizeof(runtime->graphics), true);
        if (!out)
            return -EFAULT;
        copy(out, (const uint8_t *)&runtime->graphics, sizeof(runtime->graphics));
        return 0;
    }
    case DDOS_UI_RENDER: {
        unsigned mode = r->ebx;
        if (!mode)
            return runtime->graphics.requested_mode;
        unsigned required = DDOS_GRAPHICS_SHADOW | DDOS_GRAPHICS_SSE2;
        bool available = (runtime->graphics.capabilities & required) == required;
        if (mode > DDOS_RENDER_SSE2)
            return -EINVAL;
        if (mode == DDOS_RENDER_SSE2 && !available)
            return -ENODEV;
        runtime->graphics.requested_mode = mode;
        runtime->graphics.active_mode = available && mode != DDOS_RENDER_SOFTWARE
            ? DDOS_RENDER_SSE2 : DDOS_RENDER_SOFTWARE;
        return 0;
    }
    case DDOS_UI_FONT: {
        uint8_t *name = user(p, r->ebx, DDOS_FONT_PATH, !r->ecx);
        if (!name)
            return -EFAULT;
        if (r->ecx) {
            unsigned length = 0;
            while (length < DDOS_FONT_PATH && name[length])
                ++length;
            if (!length || length == DDOS_FONT_PATH)
                return -EINVAL;
            zero(runtime->ui_font, DDOS_FONT_PATH);
            copy((uint8_t *)runtime->ui_font, name, length);
        } else {
            copy(name, (const uint8_t *)runtime->ui_font, DDOS_FONT_PATH);
        }
        return 0;
    }
    case DDOS_UI_SCALE:
        if (r->ebx) {
            if (r->ebx < DDOS_SCALE_MIN || r->ebx > DDOS_SCALE_MAX)
                return -EINVAL;
            runtime->ui_scale = r->ebx;
        }
        return runtime->ui_scale;
    case DDOS_DESKTOP_POWER:
        if (!p->can_power)
            return -EACCES;
        if (r->ebx == DDOS_POWER_OFF)
            platform_shutdown();
        else if (r->ebx == DDOS_RESTART)
            platform_reboot();
        else
            return -EINVAL;
        return -ENODEV;
    case DDOS_DOAS_EXEC: return doas_exec(p, r->ebx, r->ecx, r->edx);
    case DDOS_DOS_LOAD: return native_dos_load(p, r);
    case DDOS_DOS_CALL: return native_dos_call(p, r);
    case 2: return p->disk_grant || p->dos_runner ? -EACCES : fork_task(p);
    case 3: return io_read(p, r->ebx, r->ecx, r->edx);
    case 4: return io_write(p, r->ebx, r->ecx, r->edx);
    case 5: return openat(p, AT_FDCWD, r->ebx, r->ecx);
    case 6:
        if (!fd(p, r->ebx))
            return -EBADF;
        close_fd(p, r->ebx);
        return 0;
    case 11: {
        if (p->disk_grant || p->dos_runner)
            return -EACCES;
        char path[256];
        int error = copy_path(p, r->ebx, path);
        if (error)
            return error;
        return exec_image(p, path, r->ecx, r->edx, 0);
    }
    case 12: case 195: case 196: case 300: return by_path(p, r);
    case 37: return signal_send(p, r->ebx, r->ecx);
    case 119: return signal_return(p);
    case 174: return signal_action(p, r);
    case 175: return signal_mask(p, r);
    case 238: return signal_send(p, r->ebx, r->ecx);
    case 270:
        return r->ebx == r->ecx ? signal_send(p, r->ecx, r->edx) : -ESRCH;
    case 65: return p->group;
    case 147: return p->session;
    case 57:
        if (r->ebx && r->ebx != p->pid)
            return -ESRCH;
        p->group = r->ecx ? r->ecx : p->pid;
        return 0;
    case 66:
        if (p->group == p->pid)
            return -1;
        return p->session = p->group = p->pid;
    case 20: case 224: return p->pid;
    case 64: return p->parent;
    case 114: return wait_child(p);
    case 39: case 296: return make_directory(p, r);
    case 10: case 38: case 40: case 301: case 302: case 353: return change_entry(p, r);
    case 183: return current_directory(p, r->ebx, r->ecx);
    case 220: return directory_entries(p, r->ebx, r->ecx, r->edx);
    case 45: return set_brk(p, r->ebx);
    case 42: return make_pipe(p, r->ebx, 0);
    case 331: return make_pipe(p, r->ebx, r->ecx);
    case 41: {
        unsigned to = available_fd(p, 0);
        return to == FD_COUNT ? -EMFILE : duplicate_fd(p, r->ebx, to, false);
    }
    case 63: return duplicate_fd(p, r->ebx, r->ecx, false);
    case 54: return device_ioctl(p, r);
    case 55: case 221: return file_control(p, r);
    case 91: {
        uint32_t address = r->ebx, length = r->ecx;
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
    case 102: return legacy_socket_call(p, r->ebx, r->ecx);
    case 359: case 361: case 362: case 363: case 364: {
        unsigned op = r->eax == 359 ? 1 : r->eax == 364 ? 18 : r->eax - 359;
        uint32_t args[] = {r->ebx, r->ecx, r->edx, r->esi};
        return local_socket_call(p, op, args);
    }
    case 125: return protect_pages(p, r->ebx, r->ecx, r->edx);
    case 118: case 148: return flush_file(p, r->ebx);
    case 140: return seek(p, r);
    case 142: return select_files(p, r);
    case 143: return lock_file(p, r->ebx, r->ecx);
    case 168: return poll_files(p, r);
    case 162: case 267: case 407: return sleep_task(p, r);
    case 78: case 265: case 403: return clock_time(p, r);
    case 145: case 146: {
        if (r->edx > 16)
            return -EINVAL;
        const uint8_t *iov = user(p, r->ecx, r->edx * 8, false);
        if (!iov)
            return -EFAULT;
        int total = 0;
        for (unsigned i = 0; i < r->edx; ++i) {
            uint32_t size = read32(iov + 4);
            int count = r->eax == 145 ? io_read(p, r->ebx, read32(iov), size)
                                       : io_write(p, r->ebx, read32(iov), size);
            if (count < 0)
                return total ? total : count;
            total += count;
            if ((uint32_t)count < size)
                break;
            iov += 8;
        }
        return total;
    }
    case 192: return mmap2(p, r);
    case 197: {
        struct ext2_inode info;
        struct file *file = fd(p, r->ebx);
        if (!file)
            return -EBADF;
        if (vfs_ext2(file->volume)) {
            vfs_select(file->volume);
            if (!ext2_get_inode(file->inode, &info))
                return -EIO;
            return store_stat(p, r->ecx, file->volume, &info);
        }
        enum volume volume = file->volume;
        info.number = file->inode;
        info.kind = volume == VFS_TMP ? EXT2_REGULAR : (volume == VFS_PIPE ? 0010000 : volume == VFS_SOCKET ? 0140000 : 0020000);
        info.mode = info.kind | (volume == VFS_TMP ? 0644 :
                                 volume == VFS_DEV && info.number == MOUSE_NODE ? 0444 : 0666);
        if (physical_disk(file)) {
            info.kind = 0060000;
            info.mode = info.kind | (vfs_disk_writable(info.number - PHYSICAL_DISK_NODE) ? 0666 : 0444);
        }
        info.size = volume == VFS_TMP ? runtime->tmp_size : 0;
        return store_stat(p, r->ecx, volume, &info);
    }
    case 243: {
        uint8_t *tls = user(p, r->ebx, 16, true);
        if (!tls)
            return -EFAULT;
        uint32_t slot = read32(tls), base = read32(tls + 4);
        uint32_t limit = read32(tls + 8), flags = read32(tls + 12);
        if ((slot != UINT32_MAX && slot != 11) || (flags & ~0x51u) ||
            !(flags & 1) || limit > 0xfffff || !user(p, base, 1, false))
            return -EINVAL;
        if (slot == UINT32_MAX && p->tls_set)
            return -3;
        if (flags & 0x10)
            limit = (limit << 12) | 0xfff;
        uint32_t offset = base - p->space.base;
        uint32_t max = p->space.size - 1 - offset;
        p->space.tls_base = offset;
        p->space.tls_limit = limit < max ? limit : max;
        p->tls_set = true;
        write32(tls, 11);
        return 0;
    }
    case 258:
        if (r->ebx && !user(p, r->ebx, 4, true))
            return -EFAULT;
        p->tid_address = r->ebx;
        return p->pid;
    case 295: return openat(p, r->ebx, r->ecx, r->edx);
    default: return -ENOSYS;
    }
}

static void dispatch(struct process *p)
{
    int result = syscall(p);
    if (result == BLOCKED) {
        p->state = WAIT_IO;
        return;
    }
    p->deadline_set = false;
    if (result != RESUMED && p->state != WAIT_CHILD)
        p->space.frame.eax = result;
    if (p->state == WAIT_IO)
        p->state = RUNNABLE;
}

static int desktop_task(struct process *parent, const char *path, bool server,
                        bool can_power, struct process **out)
{
    unsigned slot = 0;
    while (slot < TASKS && runtime->tasks[slot].state != FREE)
        ++slot;
    if (slot == TASKS || runtime->next_pid == 0x7fffffffu)
        return -EAGAIN;
    struct process *child = &runtime->tasks[slot];
    zero(child, sizeof(*child));
    child->cwd = parent->cwd;
    child->cwd_volume = parent->cwd_volume;
    child->pid = runtime->next_pid++;
    child->parent = parent->pid;
    child->session = parent->session;
    child->group = parent->group;
    child->desktop_member = true;
    for (unsigned i = 0; i < 3; ++i) {
        struct file *file = fd(parent, i);
        if (file) {
            ++file->refs;
            child->files[i] = parent->files[i];
        }
    }
    native_space_init(&child->space, slot, server);
    int error = exec_image(child, path, 0, 0, 0);
    if (error) {
        for (unsigned i = 0; i < 3; ++i)
            close_fd(child, i);
        return error;
    }
    child->can_power = can_power;
    child->state = RUNNABLE;
    if (out)
        *out = child;
    return 0;
}

static int start_desktop(struct process *owner)
{
    if (!runtime->init || !native_framebuffer())
        return -ENODEV;
    if (runtime->desktop_server)
        return -EBUSY;
    int result = desktop_task(owner, "/bin/nano-X", true, false, &runtime->desktop_server);
    if (result)
        return result;
    owner->state = WAIT_DESKTOP;
    runtime->desktop_owner = owner;
    runtime->launch_manager = true;
    runtime->key = 0;
    return RESUMED;
}

static int desktop_step(const char *app)
{
    struct process *server = runtime->desktop_server;
    if (console_key() == 27)
        return 1;
    if (server->state == ZOMBIE || (runtime->desktop_manager &&
                                    runtime->desktop_manager->state == ZOMBIE))
        return -EIO;
    if (!runtime->launch_manager)
        return 0;
    for (unsigned i = 0; i < FD_COUNT; ++i) {
        const struct file *file = fd(server, i);
        if (!file || file->volume != VFS_SOCKET)
            continue;
        const struct local_socket *listener = &runtime->sockets[file->inode - 1];
        if (!listener->live || !listener->backlog || !same(listener->name, "/tmp/.nano-X"))
            continue;
        int result = desktop_task(server, "/bin/nanowm", false, false, &runtime->desktop_manager);
        if (result)
            return result;
        result = desktop_task(server, "/bin/taskbar", false, true, 0);
        if (result && result != -ENOENT)
            return result;
        if (app && (result = desktop_task(server, app, false, false, 0)))
            return result;
        runtime->launch_manager = false;
        break;
    }
    return 0;
}

static void stop_desktop(int result)
{
    struct process *owner = runtime->desktop_owner;
    for (unsigned i = 0; i < TASKS; ++i) {
        struct process *task = &runtime->tasks[i];
        if (task->desktop_member && task->state != FREE && task->state != ZOMBIE)
            finish_task(task, 0);
    }
    for (unsigned i = 0; i < TASKS; ++i)
        if (runtime->tasks[i].desktop_member)
            runtime->tasks[i].state = FREE;
    runtime->desktop_server = runtime->desktop_manager = runtime->desktop_owner = 0;
    runtime->key = 0;
    platform_clear();
    owner->space.frame.eax = result < 0 ? result : 0;
    owner->state = RUNNABLE;
}

static void native_session(enum volume volume, uint32_t directory, const char *path,
                           bool quiet, bool desktop,
                           const char *desktop_app, bool init, const char *const *arguments,
                           enum console_role role)
{
    runtime = native_init();
    if (!runtime) {
        if (!quiet)
            print("Native runtime unavailable\r\n");
        return;
    }
    zero(runtime, sizeof(*runtime));
    write32(runtime->console_mode, 0x100); /* ICRNL */
    write32(runtime->console_mode + 4, 5); /* OPOST | ONLCR */
    write32(runtime->console_mode + 8, 0x30); /* CS8 */
    runtime->console_mode[23] = 1; /* VMIN */
    runtime->init = init;
    runtime->ui_scale = DDOS_SCALE_DEFAULT;
    copy((uint8_t *)runtime->ui_font, (const uint8_t *)DDOS_DEFAULT_FONT, sizeof(DDOS_DEFAULT_FONT));
    runtime->installed_kib = platform_ram_kib();
    native_graphics_detect(&runtime->graphics);
    runtime->graphics.requested_mode = DDOS_RENDER_AUTO;
    unsigned graphics = DDOS_GRAPHICS_SHADOW | DDOS_GRAPHICS_SSE2;
    runtime->graphics.active_mode = (runtime->graphics.capabilities & graphics) == graphics
        ? DDOS_RENDER_SSE2 : DDOS_RENDER_SOFTWARE;
    struct process *initial = &runtime->tasks[0];
    initial->cwd = directory;
    initial->cwd_volume = volume;
    initial->pid = init ? 1 : 2;
    if (!init)
        initial->session = initial->group = initial->pid;
    initial->state = RUNNABLE;
    runtime->next_pid = initial->pid + 1;
    for (unsigned i = 0; i < 3; ++i) {
        runtime->files[i] = (struct file){3, 0, i != 0, VFS_DEV, 1};
        initial->files[i] = i + 1;
    }
    native_space_init(&initial->space, 0, desktop);
    int status = exec_image(initial, path, 0, 0, arguments);
    if (desktop) {
        initial->desktop_member = true;
        runtime->desktop_server = initial;
        runtime->launch_manager = !status;
    }
    if (desktop && !desktop_app && status == -ENOENT) {
        path = "/bin/nanowm";
        status = exec_image(initial, path, 0, 0, arguments);
    }
    if (status) {
        if (!quiet || (status != -ENOENT && status != -ENODEV)) {
            print("Cannot load ");
            print(path);
            print("\r\n");
        }
        return;
    }

    initial->may_doas = role == CONSOLE_DOAS;
    initial->dos_runner = role == CONSOLE_DOS;
    native_clock_start();
    unsigned slot = 0;
    while (initial->state != ZOMBIE) {
        if (runtime->desktop_server) {
            int result = desktop_step(desktop_app);
            if (result) {
                if (!runtime->desktop_owner) {
                    if (result < 0)
                        print("Desktop stopped unexpectedly\r\n");
                    return;
                }
                stop_desktop(result);
            }
        }
        runtime->now = native_millis();
        bool waiting = false;
        for (unsigned i = 0; i < TASKS; ++i) {
            struct process *p = &runtime->tasks[i];
            if (p->state == WAIT_IO || p->state == WAIT_CHILD) {
                unsigned number = pending_signal(p);
                if (number) {
                    struct native_frame *frame = &p->space.frame;
                    unsigned call = frame->eax;
                    const uint8_t *instruction = user(p, frame->eip - 2, 2, false);
                    if ((p->actions[number].flags & SA_RESTART) &&
                        (call == 3 || call == 4 || call == 114 || call == 146) &&
                        instruction && read16(instruction) == 0x80cd)
                        frame->eip -= 2;
                    else
                        frame->eax = -EINTR;
                    p->state = RUNNABLE;
                    p->deadline_set = false;
                }
            }
            if (p->state == WAIT_IO) {
                dispatch(p);
                waiting |= p->state == WAIT_IO;
            }
        }
        unsigned scan = 0;
        while (scan < TASKS && runtime->tasks[slot].state != RUNNABLE) {
            slot = (slot + 1) % TASKS;
            ++scan;
        }
        if (scan == TASKS) {
            if (waiting)
                continue;
            break;
        }
        struct process *p = &runtime->tasks[slot];
        unsigned signal = pending_signal(p);
        if (signal) {
            deliver_signal(p, signal);
            if (p->state != RUNNABLE) {
                slot = (slot + 1) % TASKS;
                continue;
            }
        }
        struct native_frame *frame = &p->space.frame;
        uint32_t started = native_millis();
        uint32_t event = native_step(&p->space);
        runtime->now = native_millis();
        p->cpu_millis += runtime->now - started;
        runtime->busy_millis += runtime->now - started;
        if (event == NATIVE_TIMER) {
            slot = (slot + 1) % TASKS;
            continue;
        }
        if (event != NATIVE_TRAP) {
            if (!slot) {
                print("Native program fault ");
                number(event & 0xff);
                print("\r\n");
            }
            finish_task(p, 11);
        } else if (frame->eax == 1 || frame->eax == 252) {
            if (!slot) {
                print("Native exit ");
                number(frame->ebx & 0xff);
                print("\r\n");
            }
            finish_task(p, (frame->ebx & 0xff) << 8);
        } else {
            dispatch(p);
        }
        slot = (slot + 1) % TASKS;
    }
}

void native_start(uint32_t directory, const char *path, bool quiet)
{
    native_session(VFS_D, directory, path, quiet, false, 0, false, 0, CONSOLE_NORMAL);
    native_clock_stop();
}

void native_start_args(enum volume volume, uint32_t directory, const char *path,
                       const char *const *arguments)
{
    native_session(volume, directory, path, false, false, 0, false, arguments, CONSOLE_NORMAL);
    native_clock_stop();
}

void native_console_doas(uint32_t directory, const char *const *arguments)
{
    native_session(VFS_D, directory, "B:/bin/doas", false, false, 0, false,
                   arguments, CONSOLE_DOAS);
    native_clock_stop();
}

void native_console_dos(uint32_t directory, const char *program, const char *tail)
{
    const char *const arguments[] = {program, tail, 0};
    native_session(VFS_D, directory, "B:/bin/dosvm", false, false, 0, false,
                   arguments, CONSOLE_DOS);
    native_clock_stop();
}

void native_init_session(void)
{
    struct ext2_inode shell;
    if (!vfs_select(VFS_B) || ext2_lookup(EXT2_ROOT, "/bin/sh", &shell) != EXT2_OK) {
        print("Runit requires BusyBox /bin/sh on B:\r\n");
        return;
    }
    native_session(VFS_B, EXT2_ROOT, "/bin/runit", false, false, 0, true, 0, CONSOLE_NORMAL);
    native_clock_stop();
}

void native_desktop(uint32_t directory, const char *app)
{
    if (!native_framebuffer()) {
        print("The desktop needs UEFI GOP. Boot with python boot.py --uefi.\r\n");
        return;
    }
    print("Starting NanoWM. Press Esc to return to DDOS.\r\n");
    native_session(VFS_D, directory, "/bin/nano-X", false, true, app, false, 0, CONSOLE_NORMAL);
    native_clock_stop();
    platform_clear();
}
