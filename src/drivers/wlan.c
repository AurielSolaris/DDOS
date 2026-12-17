#include "kernel/mm/user_memory.h"
#include "native.h"
#include <edos/net.h>

/* QEMU COM2 transports bounded status messages from the opt-in host bridge. */
static unsigned char input(unsigned reg)
{
    unsigned char value;
    __asm__ volatile ("inb %1,%0" : "=a"(value) : "d"((uint16_t)(0x2f8 + reg)));
    return value;
}

static void output(unsigned reg, uint8_t value)
{
    __asm__ volatile ("outb %0,%1" :: "a"(value), "d"((uint16_t)(0x2f8 + reg)));
}

int WlanControl(struct process *p, unsigned operation, unsigned address)
{
    if (operation != WLAN_STATUS && operation != WLAN_LIST && operation != WLAN_CONNECT)
        return -EINVAL;
    uint8_t *out = task_user_span(p, address, WLAN_BUFFER, true);
    if (!out)
        return -EFAULT;
    if (input(5) == 0xff)
        return -ENODEV;
    output(3, 0x80);
    output(0, 1);
    output(1, 0);
    output(3, 3);
    output(1, 0);
    output(2, 7);
    output(0, operation);
    unsigned start = native_millis(), length = 0;
    while (native_millis() - start < 4000) {
        if (!(input(5) & 1))
            continue;
        unsigned byte = input(0);
        if (!byte)
            return length && (out[0] == '+' || out[0] == '-') ? (int)length : -EIO;
        if (length == WLAN_BUFFER)
            return -EIO;
        out[length++] = byte;
    }
    return -ETIMEDOUT;
}
