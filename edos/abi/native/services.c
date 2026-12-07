#include "abi/dos/services.h"
#include "abi/linux_i386/syscalls.h"
#include "abi/native/services.h"
#include "kernel/mm/user_memory.h"
#include "kernel/security/doas.h"
#include "kernel/startup/desktop.h"
#include "kernel/task/process.h"
#include <edos/desktop_status.h>
#include <edos/doas.h>
#include <edos/dos.h>
#include <edos/process_status.h>

int native_service_call(struct process *p)
{
    struct native_frame *r = &p->space.frame;
    switch (r->eax) {
    case DDOS_DESKTOP_START: return start_desktop(p);
    case DDOS_GET_PROCESS_STATUS: return process_status(p, r->ebx);
    case DDOS_GET_STATUS: return desktop_status(p, r->ebx);
    case DDOS_GET_GRAPHICS: case DDOS_UI_RENDER: case DDOS_UI_FONT:
    case DDOS_UI_SCALE: case DDOS_DESKTOP_POWER: return desktop_control(p);
    case DDOS_DOAS_EXEC: return doas_exec(p, r->ebx, r->ecx, r->edx);
    case DDOS_DOS_LOAD: return native_dos_load(p, r);
    case DDOS_DOS_CALL: return native_dos_call(p, r);
    default: return linux_i386_call(p);
    }
}
