/* Create a single aligned GPT data partition on an unused DDOS disk. */
#include <errno.h>
#include <err.h>
#include <fcntl.h>
#include <libfdisk.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

enum { SECTOR_BYTES = 512, GPT_FRONT_SECTORS = 34, GPT_BACK_SECTORS = 33 };

static int empty_sectors(int disk, off_t offset, unsigned sectors)
{
    unsigned char buffer[8 * SECTOR_BYTES];
    if (lseek(disk, offset, SEEK_SET) < 0)
        return -1;
    unsigned remaining = sectors * SECTOR_BYTES;
    while (remaining) {
        unsigned length = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
        ssize_t count = read(disk, buffer, length);
        if (count < 0)
            return -1;
        if (!count) {
            errno = EIO;
            return -1;
        }
        for (unsigned i = 0; i < (unsigned)count; ++i)
            if (buffer[i])
                return 0;
        remaining -= count;
    }
    return 1;
}

static void check(int result, const char *operation)
{
    if (result) {
        errno = result < 0 ? -result : EIO;
        err(EXIT_FAILURE, "%s", operation);
    }
}

int main(int argc, char **argv)
{
    if (argc != 2)
        errx(EXIT_FAILURE, "Usage: auto-part DEVICE");
    const char *path = argv[1];
    int disk = open(path, O_RDWR | O_EXCL | O_CLOEXEC);
    if (disk < 0)
        err(EXIT_FAILURE, "%s", path);
    struct stat info;
    if (fstat(disk, &info) < 0)
        err(EXIT_FAILURE, "%s", path);
    if (!S_ISBLK(info.st_mode))
        errx(EXIT_FAILURE, "%s: select a physical disk", path);

    struct fdisk_context *context = fdisk_new_context();
    if (!context)
        err(EXIT_FAILURE, "allocate partition editor");
    fdisk_disable_dialogs(context, 1);
    check(fdisk_assign_device_by_fd(context, disk, path, 0), "probe disk");
    if (fdisk_has_label(context) || fdisk_get_collision(context))
        errx(EXIT_FAILURE, "%s: existing partition table or filesystem signature", path);
    fdisk_sector_t sectors = fdisk_get_nsectors(context);
    if (fdisk_get_sector_size(context) != SECTOR_BYTES ||
        sectors <= GPT_FRONT_SECTORS + GPT_BACK_SECTORS)
        errx(EXIT_FAILURE, "%s: disk geometry cannot fit the partition table", path);

    int front = empty_sectors(disk, 0, GPT_FRONT_SECTORS);
    if (front < 0)
        err(EXIT_FAILURE, "read primary partition area");
    int back = empty_sectors(disk, (sectors - GPT_BACK_SECTORS) * SECTOR_BYTES,
                             GPT_BACK_SECTORS);
    if (back < 0)
        err(EXIT_FAILURE, "read backup partition area");
    if (!front || !back)
        errx(EXIT_FAILURE, "%s: partition table areas contain data", path);

    check(fdisk_create_disklabel(context, "gpt"), "create GPT");
    struct fdisk_partition *partition = fdisk_new_partition();
    if (!partition)
        err(EXIT_FAILURE, "allocate partition");
    fdisk_partition_partno_follow_default(partition, 1);
    fdisk_partition_start_follow_default(partition, 1);
    fdisk_partition_end_follow_default(partition, 1);
    check(fdisk_add_partition(context, partition, NULL), "add data partition");
    fdisk_unref_partition(partition);
    check(fdisk_write_disklabel(context), "write partition table");
    if (fsync(disk) || close(disk))
        err(EXIT_FAILURE, "flush partition table");
    fdisk_unref_context(context);
    printf("%s: created GPT with one data partition\n", path);
    return EXIT_SUCCESS;
}
