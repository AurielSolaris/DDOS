#ifndef EDOS_INTERNAL_KERNEL_IO_LOCAL_H
#define EDOS_INTERNAL_KERNEL_IO_LOCAL_H

#include "kernel/task/context.h"

struct file;

int make_pipe(struct process *p, unsigned address, unsigned flags);
const char *named_pipe_path(const char *path);
int open_named_pipe(struct process *p, const char *name, unsigned flags);
int read_pipe(const struct file *file, uint8_t *data, unsigned count);
int write_pipe(struct process *p, const struct file *file, const uint8_t *data, unsigned count);
enum local_operation {
    LOCAL_OPEN, LOCAL_BIND, LOCAL_CONNECT, LOCAL_LISTEN, LOCAL_ACCEPT, LOCAL_ACCEPT_FLAGS,
};
int local_socket_call(struct process *p, enum local_operation op, const uint32_t args[4]);

void close_local_endpoint(const struct file *file);
unsigned local_events(const struct file *file, unsigned events);
bool local_listener(const struct file *file, const char *path);

#endif
