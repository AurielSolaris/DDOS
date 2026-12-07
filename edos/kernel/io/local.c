#include "bytes.h"
#include "kernel/io/files.h"
#include "kernel/io/local.h"
#include "kernel/io/local_state.h"
#include "kernel/memory_ops.h"
#include "kernel/mm/user_memory.h"

static struct ipc_state *state;

void ipc_bind(struct ipc_state *storage)
{
    state = storage;
}

static struct pipe *free_pipe(void)
{
    for (unsigned i = 0; i < PIPE_COUNT; ++i) {
        struct pipe *pipe = &state->pipes[i];
        if (!pipe->ends[0] && !pipe->ends[1]) {
            zero(pipe, sizeof(*pipe));
            return pipe;
        }
    }
    return 0;
}

static int pipe_endpoint(struct process *p, struct pipe *pipe, unsigned end, unsigned flags)
{
    unsigned number = available_fd(p, 0), slot = available_file();
    if (number == FD_COUNT || slot == FILE_COUNT)
        return -EMFILE;
    *file_at(slot) = (struct file){pipe - state->pipes + 1, end,
                                       flags & ~O_CLOEXEC, VFS_PIPE, 1};
    p->files[number] = pipe->ends[end] = slot + 1;
    if (flags & O_CLOEXEC)
        p->cloexec |= 1u << number;
    return number;
}

int make_pipe(struct process *p, unsigned address, unsigned flags)
{
    if (flags & ~(O_CLOEXEC | O_NONBLOCK))
        return -EINVAL;
    uint8_t *out = task_user_span(p, address, 8, true);
    if (!out)
        return -EFAULT;
    struct pipe *pipe = free_pipe();
    if (!pipe)
        return -ENOSPC;
    int read_end = pipe_endpoint(p, pipe, 0, flags);
    if (read_end < 0)
        return read_end;
    int write_end = pipe_endpoint(p, pipe, 1, flags | 1);
    if (write_end < 0) {
        close_fd(p, read_end);
        return write_end;
    }
    pipe->connected = true;
    write32(out, read_end);
    write32(out + 4, write_end);
    return 0;
}

const char *named_pipe_path(const char *path)
{
    const char prefix[] = "\\\\.\\pipe\\";
    for (unsigned i = 0; i < sizeof(prefix) - 1; ++i) {
        unsigned c = (unsigned char)path[i];
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        if (c != (unsigned char)prefix[i])
            return 0;
    }
    return path + sizeof(prefix) - 1;
}

int open_named_pipe(struct process *p, const char *name, unsigned flags)
{
    unsigned allowed = 2 | O_NONBLOCK | O_CLOEXEC | O_LARGEFILE | O_CREAT | O_EXCL;
    bool server = flags & O_CREAT;
    if (!*name || (flags & 3) != 2 || (flags & ~allowed) ||
        server != !!(flags & O_EXCL))
        return -EINVAL;
    char key[32];
    unsigned len = 0;
    while (name[len] && len < sizeof(key) - 1) {
        unsigned c = (unsigned char)name[len];
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
            return -EINVAL;
        key[len++] = c;
    }
    if (name[len])
        return -ENAMETOOLONG;
    key[len] = 0;
    for (unsigned i = 0; i < PIPE_COUNT; ++i) {
        struct pipe *pipe = &state->pipes[i];
        if ((!pipe->ends[0] && !pipe->ends[1]) || !same(pipe->name, key))
            continue;
        if (server)
            return -EEXIST;
        if (!pipe->ends[0] || pipe->connected)
            return -EAGAIN;
        int result = pipe_endpoint(p, pipe, 1, flags & ~(O_CREAT | O_EXCL));
        if (result >= 0)
            pipe->connected = true;
        return result;
    }
    if (!server)
        return -ENOENT;
    struct pipe *pipe = free_pipe();
    if (!pipe)
        return -ENOSPC;
    copy((uint8_t *)pipe->name, (const uint8_t *)key, len + 1);
    return pipe_endpoint(p, pipe, 0, flags & ~(O_CREAT | O_EXCL));
}

int read_pipe(const struct file *file, uint8_t *data, unsigned count)
{
    const unsigned end = file->position;
    struct pipe *pipe = &state->pipes[file->inode - 1];
    struct pipe_queue *queue = &pipe->input[end];
    if (!queue->size) {
        if (pipe->connected && !pipe->ends[end ^ 1])
            return 0;
        return file->flags & O_NONBLOCK ? -EAGAIN : BLOCKED;
    }
    if (count > queue->size)
        count = queue->size;
    for (unsigned i = 0; i < count; ++i)
        data[i] = queue->bytes[(queue->start + i) % PIPE_BYTES];
    queue->start = (queue->start + count) % PIPE_BYTES;
    queue->size -= count;
    return count;
}

int write_pipe(struct process *p, const struct file *file, const uint8_t *data, unsigned count)
{
    unsigned peer = file->position ^ 1;
    struct pipe *pipe = &state->pipes[file->inode - 1];
    struct pipe_queue *queue = &pipe->input[peer];
    if (!pipe->ends[peer]) {
        if (pipe->connected) {
            p->pending |= 1u << (SIGPIPE - 1);
            return -EPIPE;
        }
        return file->flags & O_NONBLOCK ? -EAGAIN : BLOCKED;
    }
    unsigned room = PIPE_BYTES - queue->size;
    if (!room || (count <= PIPE_BYTES && room < count))
        return file->flags & O_NONBLOCK ? -EAGAIN : BLOCKED;
    if (count > room)
        count = room;
    for (unsigned i = 0; i < count; ++i)
        queue->bytes[(queue->start + queue->size + i) % PIPE_BYTES] = data[i];
    queue->size += count;
    return count;
}

static int local_socket_open(struct process *p, unsigned family, unsigned type, unsigned protocol)
{
    if (family != 1 || (type & ~(O_NONBLOCK | O_CLOEXEC)) != 1 || protocol)
        return -EAFNOSUPPORT;
    unsigned number = available_fd(p, 0), slot = available_file(), index = 0;
    while (index < PIPE_COUNT && state->sockets[index].live)
        ++index;
    if (number == FD_COUNT || slot == FILE_COUNT || index == PIPE_COUNT)
        return -EMFILE;
    struct local_socket *socket = &state->sockets[index];
    zero(socket, sizeof(*socket));
    socket->live = true;
    *file_at(slot) = (struct file){index + 1, 0, 2 | (type & O_NONBLOCK), VFS_SOCKET, 1};
    p->files[number] = slot + 1;
    if (type & O_CLOEXEC)
        p->cloexec |= 1u << number;
    return number;
}

static int local_address(struct process *p, unsigned address, unsigned length, char name[64])
{
    if (length < 4 || length > 110)
        return -EINVAL;
    const uint8_t *value = task_user_span(p, address, length, false);
    if (!value)
        return -EFAULT;
    if (read16(value) != 1)
        return -EAFNOSUPPORT;
    if (value[2] != '/')
        return -EINVAL;
    unsigned size = 0;
    while (size + 2 < length && value[size + 2] && size < 63) {
        name[size] = value[size + 2];
        ++size;
    }
    if (size + 2 < length && value[size + 2])
        return -ENAMETOOLONG;
    name[size] = 0;
    return 0;
}

int local_socket_call(struct process *p, enum local_operation op, const uint32_t args[4])
{
    if (op == LOCAL_OPEN)
        return local_socket_open(p, args[0], args[1], args[2]);
    struct file *file = fd(p, args[0]);
    if (!file)
        return -EBADF;
    if (file->volume != VFS_SOCKET)
        return -EINVAL;
    struct local_socket *socket = &state->sockets[file->inode - 1];
    if (op == LOCAL_LISTEN) {
        if (!socket->name[0])
            return -EINVAL;
        socket->backlog = args[1] >= PIPE_COUNT ? PIPE_COUNT : args[1] ? args[1] : 1;
        return 0;
    }
    if (op == LOCAL_ACCEPT || op == LOCAL_ACCEPT_FLAGS) {
        unsigned flags = op == LOCAL_ACCEPT_FLAGS ? args[3] : 0;
        if (!socket->backlog || flags & ~(O_NONBLOCK | O_CLOEXEC))
            return -EINVAL;
        uint8_t *size = args[1] ? task_user_span(p, args[2], 4, true) : 0;
        if (args[1] && !size)
            return -EFAULT;
        unsigned available = size ? read32(size) : 0;
        unsigned width = available < 2 ? available : 2;
        uint8_t *address = width ? task_user_span(p, args[1], width, true) : 0;
        if (width && !address)
            return -EFAULT;
        if (!socket->count)
            return file->flags & O_NONBLOCK ? -EAGAIN : BLOCKED;
        unsigned number = available_fd(p, 0);
        if (number == FD_COUNT)
            return -EMFILE;
        unsigned id = socket->accepted[0];
        --socket->count;
        for (unsigned i = 0; i < socket->count; ++i)
            socket->accepted[i] = socket->accepted[i + 1];
        p->files[number] = id;
        file_at(id - 1)->flags |= flags & O_NONBLOCK;
        if (flags & O_CLOEXEC)
            p->cloexec |= 1u << number;
        if (width)
            address[0] = 1;
        if (width == 2)
            address[1] = 0;
        if (size)
            write32(size, 2);
        return number;
    }
    if ((op != LOCAL_BIND && op != LOCAL_CONNECT) || socket->name[0])
        return -EINVAL;
    char name[64];
    int err = local_address(p, args[1], args[2], name);
    if (err)
        return err;
    struct local_socket *peer = 0;
    for (unsigned i = 0; i < PIPE_COUNT; ++i) {
        struct local_socket *candidate = &state->sockets[i];
        if (candidate->live && same(candidate->name, name)) {
            peer = candidate;
            break;
        }
    }
    if (op == LOCAL_BIND) {
        if (peer)
            return -EADDRINUSE;
        for (unsigned i = 0; (socket->name[i] = name[i]); ++i)
            ;
        return 0;
    }
    if (!peer || !peer->backlog)
        return -ECONNREFUSED;
    if (peer->count >= peer->backlog)
        return -EAGAIN;
    unsigned slot = available_file();
    struct pipe *pipe = free_pipe();
    if (!pipe || slot == FILE_COUNT)
        return -ENOSPC;
    unsigned inode = pipe - state->pipes + 1;
    *file_at(slot) = (struct file){inode, 0, 2, VFS_PIPE, 1};
    pipe->ends[0] = slot + 1;
    pipe->ends[1] = p->files[args[0]];
    pipe->connected = true;
    peer->accepted[peer->count++] = slot + 1;
    socket->live = false;
    file->inode = inode;
    file->position = 1;
    file->volume = VFS_PIPE;
    return 0;
}

void close_local_endpoint(const struct file *file)
{
    if (file->volume == VFS_PIPE) {
        state->pipes[file->inode - 1].ends[file->position] = 0;
    } else if (file->volume == VFS_SOCKET) {
        struct local_socket *socket = &state->sockets[file->inode - 1];
        for (unsigned i = 0; i < socket->count; ++i) {
            struct file *pending = file_at(socket->accepted[i] - 1);
            --pending->refs;
            state->pipes[pending->inode - 1].ends[0] = 0;
        }
        socket->live = false;
    }
}

unsigned local_events(const struct file *file, unsigned events)
{
    if (file->volume == VFS_SOCKET)
        return state->sockets[file->inode - 1].count ? POLLIN : 0;
    if (file->volume == VFS_PIPE) {
        const struct pipe *pipe = &state->pipes[file->inode - 1];
        unsigned end = file->position, peer = end ^ 1;
        if (!pipe->input[end].size)
            events &= ~POLLIN;
        if (!pipe->ends[peer] || pipe->input[peer].size == PIPE_BYTES)
            events &= ~POLLOUT;
        if (pipe->connected && !pipe->ends[peer])
            events |= (file->flags & 3) == 1 ? POLLERR : POLLHUP;
    }
    return events;
}

bool local_listener(const struct file *file, const char *path)
{
    if (!file || file->volume != VFS_SOCKET)
        return false;
    const struct local_socket *listener = &state->sockets[file->inode - 1];
    return listener->live && listener->backlog && same(listener->name, path);
}
