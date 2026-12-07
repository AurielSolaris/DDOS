#ifndef DDOS_PLATFORM_H
#define DDOS_PLATFORM_H

#include <stdbool.h>
#include <stdint.h>

void platform_putc(unsigned character);
unsigned platform_getc(void);
unsigned platform_try_getc(void);
void platform_clear(void);
void platform_cursor(unsigned row, unsigned column);
void platform_erase_line(void);
enum { PLATFORM_REVERSE = 0x100 };
void platform_shutdown(void);
void platform_reboot(void);
bool platform_has_mouse(void);
bool platform_mouse_pending(void);
bool platform_mouse_read(uint8_t packet[3]);
bool platform_read(unsigned sector, void *buffer);
bool platform_uses_bios(void);
bool platform_boot_option(const char *option);
uint32_t platform_ram_kib(void);
uint32_t qemu_ram_kib(void);

#endif
