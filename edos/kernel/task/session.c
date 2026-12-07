#include "abi/native/services.h"
#include "console.h"
#include "ext2.h"
#include "kernel/exec/image.h"
#include "kernel/io/devices.h"
#include "kernel/memory_ops.h"
#include "kernel/mm/user_memory.h"
#include "kernel/startup/desktop.h"
#include "kernel/task/process.h"
#include "kernel/task/scheduler.h"
#include "kernel/task/session_storage.h"
#include "kernel/task/signals.h"
#include "platform.h"

enum console_role { CONSOLE_NORMAL, CONSOLE_DOAS, CONSOLE_DOS };

static void native_session(enum volume volume, uint32_t directory, const char *path,
                           bool quiet, bool desktop,
                           const char *desktop_app, bool init, const char *const *arguments,
                           enum console_role role)
{
    struct session_storage *storage = native_init();
    if (!storage) {
        if (!quiet)
            print("Native runtime unavailable\r\n");
        return;
    }
    zero(storage, sizeof(*storage));
    tasks_bind(&storage->tasks);
    files_bind(&storage->files);
    ipc_bind(&storage->ipc);
    console_bind(&storage->console);
    desktop_bind(&storage->desktop);
    console_prepare();
    desktop_prepare(init);
    struct process *initial = task_at(0);
    initial->cwd = directory;
    initial->cwd_volume = volume;
    initial->pid = init ? 1 : 2;
    if (!init)
        initial->session = initial->group = initial->pid;
    initial->state = RUNNABLE;
    task_begin(initial->pid);
    stdio_attach(initial);
    native_space_init(&initial->space, 0, desktop);
    int status = exec_image(initial, path, 0, 0, arguments);
    if (desktop)
        desktop_attach(initial, !status);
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
    schedule_session(initial, desktop_app);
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
