#include "kernel/exec/image.h"
#include "kernel/io/devices.h"
#include "kernel/memory_ops.h"
#include "kernel/mm/user_memory.h"
#include "kernel/security/doas.h"

int doas_exec(struct process *p, uint32_t command_address, uint32_t device_address,
                     uint32_t dos_address)
{
    if (!p->may_doas)
        return -EACCES;
    p->may_doas = false;
    char command[256], device[256];
    int result = copy_path(p, command_address, command);
    if (!result)
        result = copy_path(p, device_address, device);
    if (result)
        return result;

    bool dos = same(command, "dos");
    const char *program;
    if (dos)
        program = "B:/bin/dosvm";
    else if (same(command, "cfdisk"))
        program = "B:/bin/cfdisk";
    else if (same(command, "auto-part"))
        program = "B:/bin/auto-part";
    else
        return -EACCES;

    struct vfs_path route = native_path(device, p->cwd_volume);
    unsigned disk_node = route.volume == VFS_DEV ? node(virtual_name(route.name)) : 0;
    if (disk_node < PHYSICAL_DISK_NODE)
        return -ENODEV;
    if (!vfs_disk_writable(disk_node - PHYSICAL_DISK_NODE))
        return -EACCES;

    char dos_program[256];
    if (dos && (result = copy_path(p, dos_address, dos_program)))
        return result;
    const char *const arguments[] = {dos ? dos_program : device, dos ? "" : 0, 0};
    result = exec_image(p, program, 0, 0, arguments);
    if (result)
        return result;
    p->disk_grant = disk_node;
    p->dos_runner = dos;
    if (!dos)
        native_space_elevate(&p->space);
    return 0;
}
