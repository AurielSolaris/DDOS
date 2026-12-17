#include "abi/linux_i386/syscalls.h"
#include "abi/native/services.h"
#include "bytes.h"
#include "kernel/mm/user_memory.h"

/* Zero denotes an unsupported Linux service. Never truncate a guest number. */
unsigned linux_i386_translate(unsigned number)
{
    static const uint16_t services[] = {
        [1] = NtExitThread, /* exit */
        [2] = NtCloneProcess, /* fork */
        [3] = NtReadFile, /* read */
        [4] = NtWriteFile, /* write */
        [5] = NtOpenFileA, /* open */
        [6] = NtCloseHandle, /* close */
        [10] = NtDeleteFileA, /* unlink */
        [11] = NtReplaceProcessImageA, /* execve */
        [12] = NtSetCurrentDirectoryA, /* chdir */
        [20] = NtGetCurrentProcessId, /* getpid */
        [37] = NtSendProcessSignal, /* kill */
        [38] = NtMoveFileA, /* rename */
        [39] = NtCreateDirectoryA, /* mkdir */
        [40] = NtRemoveDirectoryA, /* rmdir */
        [41] = NtDuplicateHandle, /* dup */
        [42] = NtCreatePipe, /* pipe */
        [45] = NtSetProgramBreak, /* brk */
        [54] = NtDeviceIoControl, /* ioctl */
        [55] = NtControlHandle, /* fcntl */
        [57] = NtSetProcessGroupId, /* setpgid */
        [63] = NtDuplicateHandleTo, /* dup2 */
        [64] = NtGetParentProcessId, /* getppid */
        [65] = NtGetProcessGroupId, /* getpgrp */
        [66] = NtCreateSession, /* setsid */
        [78] = NtGetTimeOfDay, /* gettimeofday */
        [91] = NtUnmapViewOfFile, /* munmap */
        [102] = NtDispatchSocketCall, /* socketcall */
        [114] = NtWaitForChildProcess, /* wait4 */
        [118] = NtFlushFileBuffers, /* fsync */
        [119] = NtReturnFromSignal, /* sigreturn */
        [125] = NtVirtualProtect, /* mprotect */
        [140] = NtSetFilePointerEx, /* _llseek */
        [142] = NtWaitForHandleSets, /* _newselect */
        [143] = NtLockFileEx, /* flock */
        [145] = NtReadFileScatter, /* readv */
        [146] = NtWriteFileGather, /* writev */
        [147] = NtGetSessionId, /* getsid */
        [148] = NtFlushFileData, /* fdatasync */
        [162] = NtSleepRelative, /* nanosleep */
        [168] = NtPollHandles, /* poll */
        [174] = NtSetSignalAction, /* rt_sigaction */
        [175] = NtSetSignalMask, /* rt_sigprocmask */
        [183] = NtGetCurrentDirectoryA, /* getcwd */
        [192] = NtMapViewOfFilePages, /* mmap2 */
        [195] = NtGetFileAttributesExA, /* stat64 */
        [196] = NtGetLinkAttributesA, /* lstat64 */
        [197] = NtGetFileInformationByHandle, /* fstat64 */
        [220] = NtQueryDirectoryEntries, /* getdents64 */
        [221] = NtControlHandle64, /* fcntl64 */
        [224] = NtGetCurrentThreadId, /* gettid */
        [238] = NtSendThreadSignal, /* tkill */
        [243] = NtSetThreadArea, /* set_thread_area */
        [252] = NtExitProcess, /* exit_group */
        [258] = NtSetThreadIdAddress, /* set_tid_address */
        [265] = NtQueryClock32, /* clock_gettime */
        [267] = NtSleepUntil32, /* clock_nanosleep */
        [270] = NtSendGroupThreadSignal, /* tgkill */
        [295] = NtOpenFileAtA, /* openat */
        [296] = NtCreateDirectoryAtA, /* mkdirat */
        [300] = NtGetFileAttributesAtA, /* fstatat64 */
        [301] = NtDeleteEntryAtA, /* unlinkat */
        [302] = NtMoveFileAtA, /* renameat */
        [331] = NtCreatePipeEx, /* pipe2 */
        [353] = NtMoveFileAtExA, /* renameat2 */
        [359] = NtCreateSocket, /* socket */
        [361] = NtWSABind, /* bind */
        [362] = NtConnectSocket, /* connect */
        [363] = NtWSAListen, /* listen */
        [364] = NtWSAAcceptEx, /* accept4 */
        [403] = NtQueryClock64, /* clock_gettime64 */
        [407] = NtSleepUntil64, /* clock_nanosleep_time64 */
    };
    return number < sizeof(services) / sizeof(services[0]) ? services[number] : 0;
}

int linux_socketcall(struct process *p, unsigned op, unsigned address)
{
    if (op < 1 || (op > 5 && op != 18))
        return -ENOSYS;
    unsigned count = op == 4 ? 2 : op == 18 ? 4 : 3;
    const uint8_t *input = task_user_span(p, address, count * 4, false);
    if (!input)
        return -EFAULT;
    uint32_t args[4];
    for (unsigned i = 0; i < count; ++i)
        args[i] = read32(input + i * 4);
    static const enum local_operation operations[] = {
        LOCAL_OPEN, LOCAL_BIND, LOCAL_CONNECT, LOCAL_LISTEN, LOCAL_ACCEPT,
    };
    return NtSocketOperation(p, op == 18 ? LOCAL_ACCEPT_FLAGS : operations[op - 1], args);
}
