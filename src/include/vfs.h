#ifndef DDOS_VFS_H
#define DDOS_VFS_H

#include <stdbool.h>

enum volume { VFS_A, VFS_B, VFS_C, VFS_D, VFS_E, VFS_DEV, VFS_TMP, VFS_PIPE, VFS_SOCKET, VFS_TCP, VFS_INVALID };

struct vfs_path {
    enum volume volume;
    const char *name;
};

enum { VFS_PHYSICAL_DISKS = 3 };
struct block_device;
int vfs_physical_disk(const char *path);
const struct block_device *vfs_disk(unsigned disk);
bool vfs_disk_writable(unsigned disk);

void vfs_mount(void);
bool vfs_select(enum volume);
static inline bool vfs_ext2(enum volume volume)
{
    return volume == VFS_B || volume == VFS_D || volume == VFS_E;
}
struct vfs_path vfs_resolve(const char *path, enum volume current, bool posix);

#endif