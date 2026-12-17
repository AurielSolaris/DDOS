#include "ne2000.h"

/* QEMU ISA NE2000, polled byte-wide remote DMA. Pages 40-45 hold TX. */
enum { BASE = 0x300, FIRST = 0x46, END = 0x80, DATA = 16, CMD = 0, BOUNDARY = 3, ISR = 7 };
static void put(unsigned reg, uint8_t value)
{
    __asm__ volatile("outb %0,%1" ::"a"(value), "d"((uint16_t)(BASE + reg)));
}
static uint8_t get(unsigned reg)
{
    uint8_t value;
    __asm__ volatile("inb %1,%0" : "=a"(value) : "d"((uint16_t)(BASE + reg)));
    return value;
}
static void dma(unsigned address, unsigned length, unsigned command)
{
    put(8, address);
    put(9, address >> 8);
    put(10, length);
    put(11, length >> 8);
    put(CMD, command);
}
int NeInitialize(void)
{
    put(31, get(31));
    if (get(ISR) != 0x80)
        return 0;
    put(CMD, 0x21);
    put(14, 0x48);
    put(10, 0);
    put(11, 0);
    put(12, 6); /* Broadcast and IPv6 neighbor discovery multicast. */
    put(13, 2);
    put(1, FIRST);
    put(2, END);
    put(BOUNDARY, FIRST);
    put(ISR, 255);
    put(15, 0);
    put(CMD, 0x61);
    const uint8_t mac[] = {0x52, 0x54, 0, 0x12, 0x34, 0x56};
    for (unsigned i = 0; i < 6; i++)
        put(1 + i, mac[i]);
    put(7, FIRST + 1);
    for (unsigned i = 8; i < 16; ++i)
        put(i, 255);
    put(CMD, 0x22);
    put(13, 0);
    return 1;
}
void NeTransmit(uint8_t *frame, unsigned length)
{
    dma(0x4000, length < 60 ? 60 : length, 0x12);
    for (unsigned i = 0; i < length; i++)
        put(DATA, frame[i]);
    while (length < 60) {
        put(DATA, 0);
        length++;
    }
    put(4, 0x40);
    put(5, length);
    put(6, length >> 8);
    put(CMD, 0x26);
}
unsigned NeReceive(uint8_t *frame)
{
    unsigned page = get(BOUNDARY) + 1;
    if (page == END)
        page = FIRST;
    put(CMD, 0x62);
    unsigned current = get(7);
    put(CMD, 0x22);
    if (current == page)
        return 0;
    dma(page << 8, 4, 10);
    unsigned status = get(DATA), next = get(DATA), length = get(DATA);
    length += get(DATA) << 8;
    if (next < FIRST || next >= END) {
        NeInitialize();
        return 0;
    }
    if ((status & 1) && length >= 18 && length <= FRAME_SIZE + 4) {
        length -= 4;
        dma((page << 8) + 4, length, 10);
        for (unsigned i = 0; i < length; i++)
            frame[i] = get(DATA);
    } else
        length = 0;
    put(BOUNDARY, next == FIRST ? END - 1 : next - 1);
    put(ISR, 255);
    return length;
}
