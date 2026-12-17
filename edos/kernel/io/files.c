#include "kernel/io/net.h"
#include "block.h"
#include "bytes.h"
#include "ext2.h"
#include "kernel/io/devices.h"
#include "kernel/io/files.h"
#include "kernel/io/files_state.h"
#include "kernel/io/local.h"
#include "kernel/memory_ops.h"
#include "kernel/mm/user_memory.h"
#include "kernel/startup/desktop.h"
#include "kernel/task/deadline.h"
#include "kernel/task/process.h"
#include "platform.h"

static struct file_state *state;

void files_bind(struct file_state *storage)
{
    state = storage;
}

struct file *fd(struct process *p, uint32_t number)
{
    unsigned slot = number < FD_COUNT ? p->files[number] : 0;
    return slot ? &state->files[slot - 1] : 0;
}

static void release_file(struct file *file)
{
    if (--file->refs)
        return;
    NetClose(file);
    close_local_endpoint(file);
}

void close_fd(struct process *p, unsigned number)
{
    struct file *file = fd(p, number);
    if (file)
        release_file(file);
    p->files[number] = 0;
    p->cloexec &= ~(1u << number);
}

unsigned available_fd(struct process *p, unsigned start)
{
    while (start < FD_COUNT && p->files[start])
        ++start;
    return start;
}

unsigned available_file(void)
{
    unsigned slot = 0;
    while (slot < FILE_COUNT && state->files[slot].refs)
        ++slot;
    return slot;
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

static uint32_t start_dir(struct process *p, enum volume volume)
{
    return volume == p->cwd_volume ? p->cwd : EXT2_ROOT;
}

int file_open(struct process *p, uint32_t address, uint32_t flags)
{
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
                        const struct file *other = &state->files[i];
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
            while (name[len] && name[len] != '/' && len < sizeof(state->tmp_name))
                ++len;
            if (len >= sizeof(state->tmp_name))
                return -ENAMETOOLONG;
            if (name[len] || same(name, ".") || same(name, ".."))
                return -ENOENT;
            if (same(name, state->tmp_name)) {
                if ((flags & (O_EXCL | O_CREAT)) == (O_EXCL | O_CREAT))
                    return -EEXIST;
                if (flags & O_TRUNC)
                    state->tmp_size = 0;
            } else {
                if (!(flags & O_CREAT))
                    return -ENOENT;
                if (*state->tmp_name)
                    return -ENOSPC;
                for (unsigned i = 0; i <= len; ++i)
                    state->tmp_name[i] = name[i];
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
    state->files[slot] = (struct file){number, 0, flags & ~O_CLOEXEC, route.volume, 1};
    p->files[number_fd] = slot + 1;
    if (flags & O_CLOEXEC)
        p->cloexec |= 1u << number_fd;
    return number_fd;
}

int io_read(struct process *p, uint32_t number, uint32_t address, uint32_t size)
{
    struct file *file = fd(p, number);
    if (!file || (file->flags & 3) == 1)
        return -EBADF;
    uint8_t *target = task_user_span(p, address, size, true);
    if (!target)
        return -EFAULT;
    if (!size)
        return 0;
    if (file->volume == VFS_TCP)
        return WSARecv(file, target, size);
    if (file->volume == VFS_SOCKET)
        return -ENOTCONN;
    if (file->volume == VFS_PIPE)
        return read_pipe(file, target, size);
    if (file->volume == VFS_TMP) {
        unsigned count = file->position < state->tmp_size ? state->tmp_size - file->position : 0;
        if (count > size)
            count = size;
        if (count)
            copy(target, state->tmp_data + file->position, count);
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
        if (!c || (desktop_running() && (!p->desktop_member || c == 27)))
            return file->flags & O_NONBLOCK ? -EAGAIN : BLOCKED;
        *target = console_take_key(c);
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

int io_write(struct process *p, uint32_t number, uint32_t address, uint32_t size)
{
    struct file *file = fd(p, number);
    if (!file || !(file->flags & 3))
        return -EBADF;
    const uint8_t *source = task_user_span(p, address, size, false);
    if (!source)
        return -EFAULT;
    if (file->volume == VFS_TCP)
        return WSASend(file, source, size);
    if (file->volume == VFS_SOCKET)
        return -ENOTCONN;
    if (file->volume == VFS_PIPE)
        return size ? write_pipe(p, file, source, size) : 0;
    if (file->volume == VFS_TMP) {
        if (!size)
            return 0;
        if (file->flags & O_APPEND)
            file->position = state->tmp_size;
        if (file->position >= sizeof(state->tmp_data))
            return -ENOSPC;
        if (size > sizeof(state->tmp_data) - file->position)
            size = sizeof(state->tmp_data) - file->position;
        for (unsigned i = state->tmp_size; i < file->position; ++i)
            state->tmp_data[i] = 0;
        copy(state->tmp_data + file->position, source, size);
        file->position += size;
        if (state->tmp_size < file->position)
            state->tmp_size = file->position;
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

int seek(struct process *p, uint32_t descriptor, uint64_t offset, uint32_t result_address, unsigned whence)
{
    struct file *file = fd(p, descriptor);
    if (!file)
        return -EBADF;
    const struct block_device *disk = physical_disk(file);
    if ((!disk && file->volume == VFS_DEV) || file->volume == VFS_PIPE || file->volume == VFS_SOCKET || file->volume == VFS_TCP)
        return -ESPIPE;
    uint8_t *result = task_user_span(p, result_address, 8, true);
    if (!result)
        return -EFAULT;
    uint64_t origin = 0;
    if (whence == 1) {
        origin = file->position;
    } else if (whence == 2) {
        if (disk) {
            origin = (uint64_t)disk->sectors * BLOCK_SECTOR_BYTES;
        } else if (file->volume == VFS_TMP) {
            origin = state->tmp_size;
        } else {
            vfs_select(file->volume);
            struct ext2_inode inode;
            if (!ext2_get_inode(file->inode, &inode))
                return -EIO;
            origin = inode.size;
        }
    } else if (whence != 0) {
        return -EINVAL;
    }
    uint64_t target = origin + offset;
    if (target > (disk ? INT64_MAX : UINT32_MAX))
        return -EINVAL;
    file->position = target;
    write32(result, target);
    write32(result + 4, target >> 32);
    return 0;
}

int path_info(struct process *p, struct vfs_path route, struct ext2_inode *info)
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
    if (route.volume == VFS_TMP && same(name, state->tmp_name)) {
        info->kind = EXT2_REGULAR;
        info->mode = 0100644;
        info->size = state->tmp_size;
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

int current_directory(struct process *p, uint32_t address, uint32_t size)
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
    uint8_t *out = task_user_span(p, address, length, true);
    if (!out)
        return -EFAULT;
    copy(out, (const uint8_t *)path + start, length);
    return length;
}

int make_directory(struct process *p, uint32_t path_address)
{
    char name[256];
    int error = copy_path(p, path_address, name);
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

int directory_entries(struct process *p, uint32_t number, uint32_t dest, uint32_t length)
{
    struct file *file = fd(p, number);
    if (!file)
        return -EBADF;
    uint8_t *output = task_user_span(p, dest, length, true);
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

int change_entry(struct process *p, enum entry_operation operation,
                 uint32_t source_address, uint32_t destination_address)
{
    bool directory = operation == DIRECTORY_REMOVE;
    char name[256];
    int error = copy_path(p, source_address, name);
    if (error)
        return error;
    struct vfs_path src = vfs_resolve(name, p->cwd_volume, true);
    if (!vfs_select(src.volume))
        return -ENODEV;
    if (!vfs_ext2(src.volume) || !ext2_writable())
        return -EROFS;
    uint32_t start = start_dir(p, src.volume);
    enum ext2_result result;
    if (operation == ENTRY_RENAME) {
        char path[256];
        error = copy_path(p, destination_address, path);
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
            struct file *file = &state->files[i];
            if (file->refs && file->volume == src.volume && file->inode == item.number)
                return -EBUSY;
        }
        if (directory) {
            for (unsigned i = 0; i < TASKS; ++i) {
                struct process *task = task_at(i);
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

int duplicate_fd(struct process *p, unsigned from, unsigned to, bool cloexec)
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

int file_control(struct process *p, unsigned descriptor, unsigned command, uint32_t argument)
{
    struct file *file = fd(p, descriptor);
    if (!file)
        return -EBADF;
    unsigned mask = 1u << descriptor;
    switch (command) {
    case 0: case 1030: { /* F_DUPFD, F_DUPFD_CLOEXEC */
        if (argument >= FD_COUNT)
            return -EINVAL;
        unsigned to = available_fd(p, argument);
        return to == FD_COUNT ? -EMFILE : duplicate_fd(p, descriptor, to, command == 1030);
    }
    case 1: return !!(p->cloexec & mask);
    case 2:
        p->cloexec = (p->cloexec & ~mask) | ((argument & 1) ? mask : 0);
        return 0;
    case 3: return file->flags & (3 | O_APPEND | O_LARGEFILE | O_NONBLOCK);
    case 4: /* F_SETFL */
        file->flags = (file->flags & ~(O_APPEND | O_NONBLOCK)) | (argument & (O_APPEND | O_NONBLOCK));
        return 0;
    default: return -EINVAL;
    }
}

int lock_file(struct process *p, unsigned number, unsigned operation)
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
        const struct file *other = &state->files[i];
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

int flush_file(struct process *p, unsigned number)
{
    const struct file *file = fd(p, number);
    if (!file)
        return -EBADF;
    const struct block_device *disk = physical_disk(file);
    if (disk)
        return !(file->flags & 3) || block_flush(disk) ? 0 : -EIO;
    return vfs_ext2(file->volume) || file->volume == VFS_TMP ? 0 : -EINVAL;
}

unsigned fd_events(const struct process *p, struct file *file)
{
    if (!file)
        return POLLNVAL;
    unsigned events = (file->flags & 3) != 1 ? POLLIN : 0;
    events |= (file->flags & 3) ? POLLOUT : 0;
    if (file->volume == VFS_DEV && events & POLLIN) {
        if (file->inode == 3 && ((desktop_running() && !p->desktop_member) || !console_key()))
            events &= ~POLLIN;
        if (file->inode == MOUSE_NODE && !platform_mouse_pending())
            events &= ~POLLIN;
    }
    return local_events(file, events);
}

struct file *file_at(unsigned slot)
{
    return &state->files[slot];
}

void stdio_attach(struct process *task)
{
    for (unsigned i = 0; i < 3; ++i) {
        state->files[i] = (struct file){3, 0, i != 0, VFS_DEV, 1};
        task->files[i] = i + 1;
    }
}

unsigned temporary_size(void)
{
    return state->tmp_size;
}
