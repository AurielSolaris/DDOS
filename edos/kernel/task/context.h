#ifndef EDOS_INTERNAL_KERNEL_TASK_CONTEXT_H
#define EDOS_INTERNAL_KERNEL_TASK_CONTEXT_H

#include "native.h"
#include "x86_domains.h"

enum {
    ENOENT = 2, EIO = 5, ENOEXEC = 8, EBADF = 9, ENOMEM = 12, EACCES = 13, EFAULT = 14,
    EBUSY = 16, EXDEV = 18, ENOTEMPTY = 39,
    EEXIST = 17, ENODEV = 19, ENOTDIR = 20, EISDIR = 21, EINVAL = 22, EMFILE = 24,
    ENOSPC = 28, ESPIPE = 29, EROFS = 30, ENAMETOOLONG = 36, ENOSYS = 38,
    EINTR = 4, ESRCH = 3, ECHILD = 10, EAGAIN = 11, EPIPE = 32, ENOTTY = 25, ERANGE = 34,
    FD_COUNT = 16, FILE_COUNT = 64, TASKS = DDOS_X86_NATIVE_TASKS,
    O_CREAT = 0x40, O_EXCL = 0x80, O_TRUNC = 0x200, O_APPEND = 0x400,
    EAFNOSUPPORT = 97, EADDRINUSE = 98, ECONNRESET = 104, ENOTCONN = 107,
    ETIMEDOUT = 110, ECONNREFUSED = 111,
    BLOCKED = -4096, RESUMED = -4097, PIPE_COUNT = 16, PIPE_BYTES = 4096,
    POLLIN = 1, POLLOUT = 4, POLLERR = 8, POLLHUP = 16, POLLNVAL = 32,
    SIGCHLD = 17, SIGCONT = 18, SIGKILL = 9, SIGSTOP = 19, SIGPIPE = 13,
    SA_RESTORER = 0x04000000, SA_RESTART = 0x10000000,
    MOUSE_NODE = 5, PHYSICAL_DISK_NODE = 6,
    O_NONBLOCK = 0x800, O_NOCTTY = 0x100, O_LARGEFILE = 0x8000, O_CLOEXEC = 0x80000,
    O_DIRECTORY = 0x10000, O_NOFOLLOW = 0x20000,
    FILE_LOCK_SHARED = 1u << 29, FILE_LOCK_EXCLUSIVE = 1u << 30,
};

enum task_state { FREE, RUNNABLE, WAIT_CHILD, WAIT_IO, WAIT_DESKTOP, ZOMBIE };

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

#endif
