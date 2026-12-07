#include <ddos/process_status.h>

int ddos_process_snapshot(struct ddos_process_status *status)
{
    int result;
    __asm__ volatile ("int $0x80" : "=a"(result) :
                      "a"(DDOS_GET_PROCESS_STATUS), "b"(status) : "memory", "cc");
    return result;
}
