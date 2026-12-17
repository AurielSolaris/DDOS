#include "kernel/exec/image.h"
#include "kernel/io/devices.h"
#include "kernel/io/files.h"
#include "kernel/io/local.h"
#include "kernel/memory_ops.h"
#include "kernel/mm/user_memory.h"
#include "kernel/startup/desktop.h"
#include "kernel/startup/desktop_state.h"
#include "kernel/task/process.h"
#include "platform.h"

static struct desktop_state *state;

void desktop_bind(struct desktop_state *storage)
{
    state = storage;
}

int desktop_status(struct process *caller, uint32_t address)
{
    struct ddos_desktop_status status;
    uint8_t *output = task_user_span(caller, address, sizeof(status), true);
    if (!output)
        return -EFAULT;

    zero(&status, sizeof(status));
    status.installed_kib = state->installed_kib;
    status.task_capacity_kib = task_capacity_kib();
    status.uptime_seconds = task_now() / 1000;
    const struct native_fb *fb = native_framebuffer();
    if (fb) {
        status.width = fb->width;
        status.height = fb->height;
    }
    for (unsigned i = 0; i < TASKS; ++i) {
        const struct process *task = task_at(i);
        if (task->state == FREE || task->state == ZOMBIE)
            continue;
        struct ddos_desktop_task *info = &status.tasks[status.task_count++];
        info->pid = task->pid;
        copy((uint8_t *)info->name, (const uint8_t *)task->name, sizeof(info->name));
        info->mapped_kib = task_mapped_kib(task);
        status.mapped_kib += info->mapped_kib;
    }
    copy(output, (const uint8_t *)&status, sizeof(status));
    return 0;
}

static int desktop_task(struct process *parent, const char *path, bool server,
                        bool can_power, struct process **out)
{
    unsigned slot = task_new_slot();
    if (slot == TASKS)
        return -EAGAIN;
    struct process *child = task_at(slot);
    zero(child, sizeof(*child));
    child->cwd = parent->cwd;
    child->cwd_volume = parent->cwd_volume;
    child->pid = task_next_pid();
    child->parent = parent->pid;
    child->session = parent->session;
    child->group = parent->group;
    child->desktop_member = true;
    for (unsigned i = 0; i < 3; ++i) {
        struct file *file = fd(parent, i);
        if (file) {
            ++file->refs;
            child->files[i] = parent->files[i];
        }
    }
    native_space_init(&child->space, slot, server);
    int error = exec_image(child, path, 0, 0, 0);
    if (error) {
        for (unsigned i = 0; i < 3; ++i)
            close_fd(child, i);
        return error;
    }
    child->can_power = can_power;
    child->state = RUNNABLE;
    if (out)
        *out = child;
    return 0;
}

int start_desktop(struct process *owner)
{
    if (!state->init || !native_framebuffer())
        return -ENODEV;
    if (state->desktop_server)
        return -EBUSY;
    int result = desktop_task(owner, "/bin/nano-X", true, false, &state->desktop_server);
    if (result)
        return result;
    owner->state = WAIT_DESKTOP;
    state->desktop_owner = owner;
    state->launch_manager = true;
    console_discard_key();
    return RESUMED;
}

int desktop_step(const char *app)
{
    struct process *server = state->desktop_server;
    if (console_key() == 27)
        return 1;
    if (server->state == ZOMBIE || (state->desktop_manager &&
                                    state->desktop_manager->state == ZOMBIE))
        return -EIO;
    if (!state->launch_manager)
        return 0;
    for (unsigned i = 0; i < FD_COUNT; ++i) {
        const struct file *file = fd(server, i);
        if (!local_listener(file, "/tmp/.nano-X"))
            continue;
        int result = desktop_task(server, "/bin/nanowm", false, false, &state->desktop_manager);
        if (result)
            return result;
        result = desktop_task(server, "/bin/taskbar", false, true, 0);
        if (result && result != -ENOENT)
            return result;
        if (app && (result = desktop_task(server, app, false, false, 0)))
            return result;
        state->launch_manager = false;
        break;
    }
    return 0;
}

void stop_desktop(int result)
{
    struct process *owner = state->desktop_owner;
    for (unsigned i = 0; i < TASKS; ++i) {
        struct process *task = task_at(i);
        if (task->desktop_member && task->state != FREE && task->state != ZOMBIE)
            finish_task(task, 0);
    }
    for (unsigned i = 0; i < TASKS; ++i)
        if (task_at(i)->desktop_member)
            task_at(i)->state = FREE;
    state->desktop_server = state->desktop_manager = state->desktop_owner = 0;
    console_discard_key();
    platform_clear();
    owner->space.frame.eax = result < 0 ? result : 0;
    owner->state = RUNNABLE;
}

int desktop_control(struct process *p)
{
    const struct native_frame *r = &p->space.frame;
    switch (r->eax) {
    case NtGetGraphicsStatus: {
        uint8_t *out = task_user_span(p, r->ebx, sizeof(state->graphics), true);
        if (!out)
            return -EFAULT;
        copy(out, (const uint8_t *)&state->graphics, sizeof(state->graphics));
        return 0;
    }
    case NtDesktopRenderer: {
        unsigned mode = r->ebx;
        if (!mode)
            return state->graphics.requested_mode;
        unsigned required = DDOS_GRAPHICS_SHADOW | DDOS_GRAPHICS_SSE2;
        bool available = (state->graphics.capabilities & required) == required;
        if (mode > DDOS_RENDER_SSE2)
            return -EINVAL;
        if (mode == DDOS_RENDER_SSE2 && !available)
            return -ENODEV;
        state->graphics.requested_mode = mode;
        state->graphics.active_mode = available && mode != DDOS_RENDER_SOFTWARE
            ? DDOS_RENDER_SSE2 : DDOS_RENDER_SOFTWARE;
        return 0;
    }
    case NtDesktopFont: {
        uint8_t *name = task_user_span(p, r->ebx, DDOS_FONT_PATH, !r->ecx);
        if (!name)
            return -EFAULT;
        if (r->ecx) {
            unsigned length = 0;
            while (length < DDOS_FONT_PATH && name[length])
                ++length;
            if (!length || length == DDOS_FONT_PATH)
                return -EINVAL;
            zero(state->ui_font, DDOS_FONT_PATH);
            copy((uint8_t *)state->ui_font, name, length);
        } else {
            copy(name, (const uint8_t *)state->ui_font, DDOS_FONT_PATH);
        }
        return 0;
    }
    case NtDesktopScale:
        if (r->ebx) {
            if (r->ebx < DDOS_SCALE_MIN || r->ebx > DDOS_SCALE_MAX)
                return -EINVAL;
            state->ui_scale = r->ebx;
        }
        return state->ui_scale;
    case NtExitWindowsEx:
        if (!p->can_power)
            return -EACCES;
        if (r->ebx == DDOS_POWER_OFF)
            platform_shutdown();
        else if (r->ebx == DDOS_RESTART)
            platform_reboot();
        else
            return -EINVAL;
        return -ENODEV;
    default: return -ENOSYS;
    }
}

void desktop_prepare(bool init)
{
    state->init = init;
    state->ui_scale = DDOS_SCALE_DEFAULT;
    copy((uint8_t *)state->ui_font, (const uint8_t *)DDOS_DEFAULT_FONT, sizeof(DDOS_DEFAULT_FONT));
    state->installed_kib = platform_ram_kib();
    native_graphics_detect(&state->graphics);
    state->graphics.requested_mode = DDOS_RENDER_AUTO;
    unsigned required = DDOS_GRAPHICS_SHADOW | DDOS_GRAPHICS_SSE2;
    state->graphics.active_mode = (state->graphics.capabilities & required) == required
        ? DDOS_RENDER_SSE2 : DDOS_RENDER_SOFTWARE;
}

void desktop_attach(struct process *server, bool launch_manager)
{
    server->desktop_member = true;
    state->desktop_server = server;
    state->launch_manager = launch_manager;
}

bool desktop_running(void)
{
    return state->desktop_server != 0;
}

bool desktop_has_owner(void)
{
    return state->desktop_owner != 0;
}

bool desktop_is_server(const struct process *task)
{
    return state->desktop_server == task;
}

bool desktop_uses_sse2(void)
{
    return state->graphics.active_mode == DDOS_RENDER_SSE2;
}
