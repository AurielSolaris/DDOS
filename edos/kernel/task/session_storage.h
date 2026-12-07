#ifndef EDOS_SESSION_STORAGE_H
#define EDOS_SESSION_STORAGE_H

#include "kernel/task/process_state.h"
#include "kernel/io/files_state.h"
#include "kernel/io/local_state.h"
#include "kernel/io/devices_state.h"
#include "kernel/startup/desktop_state.h"

struct session_storage {
    struct task_table tasks;
    struct file_state files;
    struct ipc_state ipc;
    struct console_state console;
    struct desktop_state desktop;
};

_Static_assert(sizeof(struct session_storage) <= DDOS_X86_NATIVE_METADATA_PAGES * NATIVE_PAGE,
               "runtime metadata exceeds the firmware reservation");

#endif
