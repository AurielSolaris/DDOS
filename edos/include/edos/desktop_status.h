#ifndef DDOS_DESKTOP_STATUS_H
#define DDOS_DESKTOP_STATUS_H

#include <edos/services.h>

#include <stdint.h>

enum {
    DDOS_GET_STATUS = NtGetDesktopStatus, DDOS_DESKTOP_POWER = NtExitWindowsEx, DDOS_UI_SCALE = NtDesktopScale,
    DDOS_FB_PRESENT = 0x4644, DDOS_UI_FONT = NtDesktopFont,
    DDOS_GET_GRAPHICS = NtGetGraphicsStatus, DDOS_UI_RENDER = NtDesktopRenderer, DDOS_DESKTOP_START = NtStartDesktop,
    DDOS_RENDER_AUTO = 1, DDOS_RENDER_SOFTWARE = 2, DDOS_RENDER_SSE2 = 3,
    DDOS_GRAPHICS_SHADOW = 1, DDOS_GRAPHICS_SSE2 = 2,
    DDOS_FONT_PATH = 64,
    DDOS_SCALE_MIN = 75, DDOS_SCALE_MAX = 125, DDOS_SCALE_DEFAULT = 100,
    DDOS_POWER_OFF = 1, DDOS_RESTART = 2, DDOS_STATUS_TASKS = 24,
};

#define DDOS_DEFAULT_FONT "B:/fonts/Inter.woff"

struct ddos_graphics_status {
    uint32_t capabilities, requested_mode, active_mode;
    uint16_t pci_vendor, pci_device;
    char cpu[49];
};

struct ddos_desktop_task {
    uint32_t pid, mapped_kib;
    char name[20];
};

struct ddos_desktop_status {
    uint32_t installed_kib, task_capacity_kib, mapped_kib;
    uint32_t width, height, uptime_seconds, task_count;
    struct ddos_desktop_task tasks[DDOS_STATUS_TASKS];
};

#endif
