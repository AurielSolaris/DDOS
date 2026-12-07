#ifndef EDOS_INTERNAL_KERNEL_IO_DEVICES_H
#define EDOS_INTERNAL_KERNEL_IO_DEVICES_H

#include "kernel/task/context.h"

struct block_device;
struct file;

const char *virtual_name(const char *path);
unsigned node(const char *path);
const struct block_device *physical_disk(const struct file *file);
struct vfs_path native_path(const char *path, enum volume current);
int disk_io(struct file *file, const struct block_device *disk,
                   uint8_t *target, const uint8_t *source, unsigned size);
unsigned console_key(void);
void console_output(unsigned ch);
int device_ioctl(struct process *p, const struct native_frame *r);

void console_prepare(void);
void console_discard_key(void);
unsigned console_take_key(unsigned key);

#endif
