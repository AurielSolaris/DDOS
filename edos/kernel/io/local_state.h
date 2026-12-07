#ifndef EDOS_IPC_STATE_H
#define EDOS_IPC_STATE_H

#include "kernel/task/context.h"

struct pipe_queue {
    unsigned start, size;
    uint8_t bytes[PIPE_BYTES];
};
struct pipe {
    struct pipe_queue input[2];
    char name[32];
    uint8_t ends[2];
    bool connected;
};

struct local_socket {
    char name[64];
    uint8_t accepted[PIPE_COUNT];
    unsigned count, backlog;
    bool live;
};

struct ipc_state {
    struct pipe pipes[PIPE_COUNT];
    struct local_socket sockets[PIPE_COUNT];
};

void ipc_bind(struct ipc_state *storage);

#endif
