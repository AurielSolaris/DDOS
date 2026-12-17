#include "abi/dos/services.h"
#include "abi/linux_i386/syscalls.h"
#include "abi/native/services.h"
#include "kernel/io/net.h"
#include "kernel/security/doas.h"
#include "kernel/startup/desktop.h"
#include "kernel/task/process.h"

unsigned EdosServiceNumber(unsigned number)
{
    return number < 0x4000 ? linux_i386_translate(number) : number;
}

int native_service_call(struct process *p)
{
    struct native_frame *r = &p->space.frame;
    unsigned service = EdosServiceNumber(r->eax);
    switch (service) {
    case NtWlanControl: return WlanControl(p, r->ebx, r->ecx);
    case NtWSASocketA: return WSASocketA(p, 0);
    case NtWSAConnect: return WSAConnect(fd(p, r->ebx), r->ecx, r->edx);
    case NtIcmpSendEcho: return IcmpSendEcho(r->ebx);
    case NtIcmpEcho: return IcmpEcho(p, r->ebx, r->ecx);
    case NtDnsQueryA: case NtDnsQueryAAAA:
        return DnsQuery(p, r->ebx, r->ecx, service == NtDnsQueryAAAA);
    case NtStartDesktop: return start_desktop(p);
    case NtGetProcessStatus: return process_status(p, r->ebx);
    case NtGetDesktopStatus: return desktop_status(p, r->ebx);
    case NtGetGraphicsStatus: case NtDesktopRenderer: case NtDesktopFont:
    case NtDesktopScale: case NtExitWindowsEx: return desktop_control(p);
    case NtExecuteAuthorizedDiskTool: return doas_exec(p, r->ebx, r->ecx, r->edx);
    case NtDosLoadProgram: return native_dos_load(p, r);
    case NtDosInterrupt: return native_dos_call(p, r);
    default: return NtDispatchService(p, service);
    }
}
