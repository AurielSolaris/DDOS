#ifndef DDOS_WINBASE_H
#define DDOS_WINBASE_H

#include "ddos.h"

/* Synchronous EDOS handle operations. Last error uses EDOS error codes. */
typedef int HANDLE;
typedef uint32_t DWORD;
typedef int BOOL;

enum {
    INVALID_HANDLE_VALUE = -1,
    STD_INPUT_HANDLE = -10, STD_OUTPUT_HANDLE = -11, STD_ERROR_HANDLE = -12
};

static inline DWORD GetLastError(void)
{
    return errno;
}

static inline HANDLE GetStdHandle(DWORD id)
{
    switch (id) {
    case (DWORD)STD_INPUT_HANDLE: return 0;
    case (DWORD)STD_OUTPUT_HANDLE: return 1;
    case (DWORD)STD_ERROR_HANDLE: return 2;
    default: errno = 22; return INVALID_HANDLE_VALUE;
    }
}

static inline DWORD GetCurrentProcessId(void)
{
    return NtCall(NtGetCurrentProcessId, 0, 0, 0, 0, 0, 0);
}

static inline BOOL EdosTransfer(unsigned service, HANDLE file, uintptr_t buffer,
                                DWORD count, DWORD *done, void *overlapped)
{
    if (done)
        *done = 0;
    if (!done || overlapped) {
        errno = 22;
        return 0;
    }
    long result = NtCall(service, file, buffer, count, 0, 0, 0);
    if (result < 0) {
        errno = -result;
        return 0;
    }
    *done = result;
    return 1;
}

static inline BOOL ReadFile(HANDLE file, void *data, DWORD count, DWORD *done, void *overlapped)
{
    return EdosTransfer(NtReadFile, file, (uintptr_t)data, count, done, overlapped);
}

static inline BOOL WriteFile(HANDLE file, const void *data, DWORD count, DWORD *done, void *overlapped)
{
    return EdosTransfer(NtWriteFile, file, (uintptr_t)data, count, done, overlapped);
}

static inline BOOL CloseHandle(HANDLE handle)
{
    long result = NtCall(NtCloseHandle, handle, 0, 0, 0, 0, 0);
    if (result < 0)
        errno = -result;
    return result >= 0;
}

#endif
