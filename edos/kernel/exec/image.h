#ifndef EDOS_INTERNAL_KERNEL_EXEC_IMAGE_H
#define EDOS_INTERNAL_KERNEL_EXEC_IMAGE_H

#include "kernel/task/context.h"

int exec_image(struct process *p, const char *path, uint32_t argv, uint32_t envp,
                      const char *const *arguments);

#endif
