#include "abi/native/services.h"
#include "kernel/io/net.h"
#include "abi/linux_i386/syscalls.h"
#include "bytes.h"
#include "ext2.h"
#include "kernel/exec/image.h"
#include "kernel/io/devices.h"
#include "kernel/io/files.h"
#include "kernel/io/local.h"
#include "kernel/memory_ops.h"
#include "kernel/mm/user_memory.h"
#include "kernel/task/deadline.h"
#include "kernel/task/process.h"
#include "kernel/task/signals.h"

enum { AT_FDCWD = -100 };

static int store_stat(struct process *p, uint32_t address, enum volume volume,
                      const struct ext2_inode *info)
{
    /* Linux i386 stat64, with 64-bit fields aligned to four bytes. */
    uint8_t *result = task_user_span(p, address, 96, true);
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

static int by_path(struct process *p, unsigned service, struct native_frame *r)
{
    bool stat = service != NtSetCurrentDirectoryA;
    bool at = service == NtGetFileAttributesAtA;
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

static int poll_files(struct process *p, const struct native_frame *r)
{
    if (r->ecx > FD_COUNT)
        return -EINVAL;
    uint8_t *array = task_user_span(p, r->ebx, r->ecx * 8, true);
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
        sets[i] = addresses[i] ? task_user_span(p, addresses[i], 4, true) : 0;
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
    uint8_t *time = r->edi ? task_user_span(p, r->edi, 8, true) : 0;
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

static int sleep_task(struct process *p, unsigned service, const struct native_frame *r)
{
    bool wide = service == NtSleepUntil64;
    uint32_t addr = service == NtSleepRelative ? r->ebx : r->edx;
    if (service != NtSleepRelative && (r->ebx > 1 || r->ecx))
        return -EINVAL;
    const uint8_t *req = task_user_span(p, addr, wide ? 16 : 8, false);
    if (!req)
        return -EFAULT;
    unsigned seconds = read32(req), nanos = read32(req + (wide ? 8 : 4));
    if (seconds > 2147482 || nanos >= 1000000000 || (wide && read32(req + 4)))
        return -EINVAL;
    return timeout(p, seconds * 1000 + (nanos + 999999) / 1000000) ? 0 : BLOCKED;
}

static int clock_time(struct process *p, unsigned service, const struct native_frame *r)
{
    bool timeval = service == NtGetTimeOfDay;
    if (!timeval && r->ebx > 4)
        return -EINVAL;
    bool cpu_clock = !timeval && (r->ebx == 2 || r->ebx == 3);
    bool realtime = timeval || !r->ebx;
    uint32_t millis = cpu_clock ? p->cpu_millis : task_now();
    uint32_t base = realtime ? native_epoch() : 0;
    if (realtime && !base)
        return -EIO;
    bool wide = service == NtQueryClock64;
    if (timeval && !r->ebx)
        return 0;
    uint8_t *time = task_user_span(p, timeval ? r->ebx : r->ecx, wide ? 16 : 8, true);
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

int NtSocketOperation(struct process *p, enum local_operation op, const uint32_t args[4])
{
    if (op == LOCAL_OPEN && args[0] == 2) {
        if ((args[1] & ~O_CLOEXEC) != 1 || (args[2] && args[2] != 6))
            return -EINVAL;
        return WSASocketA(p, args[1]);
    }
    struct file *file = fd(p, args[0]);
    if (op == LOCAL_CONNECT && file && file->volume == VFS_TCP) {
        if (args[2] < 16)
            return -EINVAL;
        const uint8_t *sa = task_user_span(p, args[1], 16, false);
        if (!sa)
            return -EFAULT;
        if (read16(sa) != 2)
            return -EINVAL;
        return WSAConnect(file, __builtin_bswap32(read32(sa + 4)), __builtin_bswap16(read16(sa + 2)));
    }
    return local_socket_call(p, op, args);
}

int NtDispatchService(struct process *p, unsigned service)
{
    struct native_frame *r = &p->space.frame;
    switch (service) {
    case NtCloneProcess: return p->disk_grant || p->dos_runner ? -EACCES : fork_task(p);
    case NtReadFile: return io_read(p, r->ebx, r->ecx, r->edx);
    case NtWriteFile: return io_write(p, r->ebx, r->ecx, r->edx);
    case NtOpenFileA: return file_open(p, r->ebx, r->ecx);
    case NtCloseHandle:
        if (!fd(p, r->ebx))
            return -EBADF;
        close_fd(p, r->ebx);
        return 0;
    case NtReplaceProcessImageA: {
        if (p->disk_grant || p->dos_runner)
            return -EACCES;
        char path[256];
        int error = copy_path(p, r->ebx, path);
        if (error)
            return error;
        return exec_image(p, path, r->ecx, r->edx, 0);
    }
    case NtSetCurrentDirectoryA: case NtGetFileAttributesExA:
    case NtGetLinkAttributesA: case NtGetFileAttributesAtA:
        return by_path(p, service, r);
    case NtSendProcessSignal: return signal_send(p, r->ebx, r->ecx);
    case NtReturnFromSignal: return signal_return(p);
    case NtSetSignalAction: return signal_action(p, r->ebx, r->ecx, r->edx, r->esi);
    case NtSetSignalMask: return signal_mask(p, r->ebx, r->ecx, r->edx, r->esi);
    case NtSendThreadSignal: return signal_send(p, r->ebx, r->ecx);
    case NtSendGroupThreadSignal:
        return r->ebx == r->ecx ? signal_send(p, r->ecx, r->edx) : -ESRCH;
    case NtGetProcessGroupId: return p->group;
    case NtGetSessionId: return p->session;
    case NtSetProcessGroupId:
        if (r->ebx && r->ebx != p->pid)
            return -ESRCH;
        p->group = r->ecx ? r->ecx : p->pid;
        return 0;
    case NtCreateSession:
        if (p->group == p->pid)
            return -1;
        return p->session = p->group = p->pid;
    case NtGetCurrentProcessId: case NtGetCurrentThreadId: return p->pid;
    case NtGetParentProcessId: return p->parent;
    case NtWaitForChildProcess: return wait_child(p);
    case NtCreateDirectoryA: return make_directory(p, r->ebx);
    case NtCreateDirectoryAtA: return (int32_t)r->ebx == AT_FDCWD ? make_directory(p, r->ecx) : -EBADF;
    case NtDeleteFileA: return change_entry(p, ENTRY_REMOVE, r->ebx, 0);
    case NtMoveFileA: return change_entry(p, ENTRY_RENAME, r->ebx, r->ecx);
    case NtRemoveDirectoryA: return change_entry(p, DIRECTORY_REMOVE, r->ebx, 0);
    case NtDeleteEntryAtA:
        if ((int32_t)r->ebx != AT_FDCWD)
            return -EBADF;
        if (r->edx & ~0x200u)
            return -EINVAL;
        return change_entry(p, r->edx ? DIRECTORY_REMOVE : ENTRY_REMOVE, r->ecx, 0);
    case NtMoveFileAtA: case NtMoveFileAtExA:
        if ((int32_t)r->ebx != AT_FDCWD || (int32_t)r->edx != AT_FDCWD)
            return -EBADF;
        if (service == NtMoveFileAtExA && (r->edi & ~1u))
            return -EINVAL;
        return change_entry(p, ENTRY_RENAME, r->ecx, r->esi);
    case NtGetCurrentDirectoryA: return current_directory(p, r->ebx, r->ecx);
    case NtQueryDirectoryEntries: return directory_entries(p, r->ebx, r->ecx, r->edx);
    case NtSetProgramBreak: return set_brk(p, r->ebx);
    case NtCreatePipe: return make_pipe(p, r->ebx, 0);
    case NtCreatePipeEx: return make_pipe(p, r->ebx, r->ecx);
    case NtDuplicateHandle: {
        unsigned to = available_fd(p, 0);
        return to == FD_COUNT ? -EMFILE : duplicate_fd(p, r->ebx, to, false);
    }
    case NtDuplicateHandleTo: return duplicate_fd(p, r->ebx, r->ecx, false);
    case NtDeviceIoControl: return device_ioctl(p, r);
    case NtControlHandle: case NtControlHandle64: return file_control(p, r->ebx, r->ecx, r->edx);
    case NtUnmapViewOfFile: return unmap_pages(p, r->ebx, r->ecx);
    case NtDispatchSocketCall: return linux_socketcall(p, r->ebx, r->ecx);
    case NtCreateSocket: case NtWSABind: case NtConnectSocket: case NtWSAListen: case NtWSAAcceptEx: {
        static const enum local_operation operations[] = {
            LOCAL_BIND, LOCAL_CONNECT, LOCAL_LISTEN, LOCAL_ACCEPT_FLAGS,
        };
        enum local_operation op = service == NtCreateSocket ? LOCAL_OPEN : operations[service - NtWSABind];
        uint32_t args[] = {r->ebx, r->ecx, r->edx, r->esi};
        return NtSocketOperation(p, op, args);
    }
    case NtVirtualProtect: return protect_pages(p, r->ebx, r->ecx, r->edx);
    case NtFlushFileBuffers: case NtFlushFileData: return flush_file(p, r->ebx);
    case NtSetFilePointerEx: return seek(p, r->ebx, (uint64_t)r->ecx << 32 | r->edx, r->esi, r->edi);
    case NtWaitForHandleSets: return select_files(p, r);
    case NtLockFileEx: return lock_file(p, r->ebx, r->ecx);
    case NtPollHandles: return poll_files(p, r);
    case NtSleepRelative: case NtSleepUntil32: case NtSleepUntil64: return sleep_task(p, service, r);
    case NtGetTimeOfDay: case NtQueryClock32: case NtQueryClock64: return clock_time(p, service, r);
    case NtReadFileScatter: case NtWriteFileGather: {
        if (r->edx > 16)
            return -EINVAL;
        const uint8_t *iov = task_user_span(p, r->ecx, r->edx * 8, false);
        if (!iov)
            return -EFAULT;
        int total = 0;
        for (unsigned i = 0; i < r->edx; ++i) {
            uint32_t size = read32(iov + 4);
            int count = service == NtReadFileScatter ? io_read(p, r->ebx, read32(iov), size)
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
    case NtMapViewOfFilePages: return mmap2(p, r->ebx, r->ecx, r->edx, r->esi, r->edi, r->ebp);
    case NtGetFileInformationByHandle: {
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
        info.kind = volume == VFS_TMP ? EXT2_REGULAR :
                    volume == VFS_PIPE ? 0010000 :
                    (volume == VFS_SOCKET || volume == VFS_TCP) ? 0140000 : 0020000;
        info.mode = info.kind | (volume == VFS_TMP ? 0644 :
                                 volume == VFS_DEV && info.number == MOUSE_NODE ? 0444 : 0666);
        if (physical_disk(file)) {
            info.kind = 0060000;
            info.mode = info.kind | (vfs_disk_writable(info.number - PHYSICAL_DISK_NODE) ? 0666 : 0444);
        }
        info.size = volume == VFS_TMP ? temporary_size() : 0;
        return store_stat(p, r->ecx, volume, &info);
    }
    case NtSetThreadArea: {
        uint8_t *tls = task_user_span(p, r->ebx, 16, true);
        if (!tls)
            return -EFAULT;
        uint32_t slot = read32(tls), base = read32(tls + 4);
        uint32_t limit = read32(tls + 8), flags = read32(tls + 12);
        if ((slot != UINT32_MAX && slot != 11) || (flags & ~0x51u) ||
            !(flags & 1) || limit > 0xfffff || !task_user_span(p, base, 1, false))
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
    case NtSetThreadIdAddress:
        if (r->ebx && !task_user_span(p, r->ebx, 4, true))
            return -EFAULT;
        p->tid_address = r->ebx;
        return p->pid;
    case NtOpenFileAtA: return (int32_t)r->ebx == AT_FDCWD ? file_open(p, r->ecx, r->edx) : -EBADF;
    default: return -ENOSYS;
    }
}

bool NtIsExit(const struct native_frame *frame, unsigned *status)
{
    unsigned service = EdosServiceNumber(frame->eax);
    if (service != NtExitThread && service != NtExitProcess)
        return false;
    *status = frame->ebx & 0xff;
    return true;
}

bool NtRestartService(struct process *task)
{
    struct native_frame *frame = &task->space.frame;
    unsigned call = EdosServiceNumber(frame->eax);
    if (call != NtReadFile && call != NtWriteFile &&
        call != NtWaitForChildProcess && call != NtWriteFileGather)
        return false;
    const uint8_t *instruction = task_user_span(task, frame->eip - 2, 2, false);
    if (!instruction || read16(instruction) != 0x80cd)
        return false;
    frame->eip -= 2;
    return true;
}
