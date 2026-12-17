#ifndef NE2000_H
#define NE2000_H
#include <stdint.h>
enum { FRAME_SIZE = 1514 };
int NeInitialize(void);
void NeTransmit(uint8_t *frame, unsigned length);
unsigned NeReceive(uint8_t *frame);
#endif
