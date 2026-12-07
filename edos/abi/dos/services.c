#include "abi/dos/services.h"
#include "block.h"
#include "bytes.h"
#include "dos_internal.h"
#include "kernel/memory_ops.h"
#include "kernel/mm/user_memory.h"
#include "vfs.h"

int native_dos_load(struct process *p, const struct native_frame *r)
{
    if (!p->dos_runner || p->dos_memory)
        return -EACCES;
    char program[256], arguments[256];
    int error = copy_path(p, r->ebx, program);
    if (error)
        return error;
    error = copy_path(p, r->ecx, arguments);
    if (error && error != -ENOENT)
        return error;
    uint8_t *memory = task_user_span(p, r->edx, DOS_MEMORY_SIZE, true);
    uint8_t *out = task_user_span(p, r->esi, sizeof(struct dos_start), true);
    struct dos_start start;
    if (!memory || !out)
        return -EFAULT;
    if (!dos_load(program, arguments, memory, &start))
        return -ENOEXEC;
    copy(out, (const uint8_t *)&start, sizeof(start));
    p->dos_memory = r->edx;
    dos_files_begin(p->cwd);
    return 0;
}

static uint8_t *dos_span(uint8_t *memory, unsigned segment, unsigned offset, unsigned count)
{
    unsigned address = segment * 16u + offset - DOS_MEMORY_BASE;
    if (address >= DOS_MEMORY_SIZE || count > DOS_MEMORY_SIZE - address ||
        count > DOS_MEMORY_SIZE - offset)
        return 0;
    return memory + address;
}

static unsigned dos_disk_call(struct process *p, struct dos_frame *f, uint8_t *memory)
{
    enum { HEADS = 16, TRACK = 63 };
    if (!p->disk_grant || (f->dx & 255) != 0x80)
        return 1;
    unsigned number = p->disk_grant - PHYSICAL_DISK_NODE;
    const struct block_device *disk = vfs_disk(number);
    if (!vfs_disk_writable(number))
        return 3;

    unsigned op = f->ax >> 8;
    unsigned cylinders = disk->sectors / (HEADS * TRACK);
    if (cylinders > 1024)
        cylinders = 1024;
    if (!op)
        return 0;
    if (op == 8) {
        unsigned last = cylinders ? cylinders - 1 : 0;
        f->cx = (last & 255) << 8 | (last >> 2 & 0xc0) | TRACK;
        f->dx = (HEADS - 1) << 8 | 1;
        return 0;
    }
    if (op == 0x41 && f->bx == 0x55aa) {
        f->ax = 0x2100;
        f->bx = 0xaa55;
        f->cx = 1;
        return 0;
    }

    unsigned count, segment, offset;
    uint32_t lba;
    if (op == 2 || op == 3) {
        unsigned cylinder = (f->cx >> 8) | (f->cx & 0xc0) << 2;
        unsigned sector = f->cx & 63, head = f->dx >> 8;
        if (!sector || sector > TRACK || head >= HEADS || cylinder >= cylinders)
            return 4;
        lba = (cylinder * HEADS + head) * TRACK + sector - 1;
        count = f->ax & 255;
        segment = f->es;
        offset = f->bx;
    } else if (op == 0x42 || op == 0x43) {
        const uint8_t *packet = dos_span(memory, f->ds, f->si, 16);
        if (!packet || packet[0] != 16 || packet[1] || read32(packet + 12) ||
            (op == 0x43 && (f->ax & 255)))
            return 1;
        count = read16(packet + 2);
        offset = read16(packet + 4);
        segment = read16(packet + 6);
        lba = read32(packet + 8);
    } else {
        return 1;
    }

    if (!count || count > 127 || lba >= disk->sectors || count > disk->sectors - lba)
        return 4;
    uint8_t *buffer = dos_span(memory, segment, offset, count * BLOCK_SECTOR_BYTES);
    if (!buffer)
        return 9;
    native_space_elevate(&p->space);
    bool write = op == 3 || op == 0x43;
    bool ok = write ? block_write(disk, lba, count, buffer) && block_flush(disk)
                    : block_read(disk, lba, count, buffer);
    return ok ? 0 : 0x20;
}

int native_dos_call(struct process *p, const struct native_frame *r)
{
    if (!p->dos_runner || !p->dos_memory)
        return -EACCES;
    uint8_t *memory = task_user_span(p, p->dos_memory, DOS_MEMORY_SIZE, true);
    uint8_t *registers = task_user_span(p, r->ecx, sizeof(struct dos_frame), true);
    if (!memory || !registers)
        return -EFAULT;
    struct dos_frame frame;
    copy((uint8_t *)&frame, registers, sizeof(frame));
    if (r->ebx == 0x21) {
        dos_file_interrupt(&frame, memory);
    } else if (r->ebx == 0x13) {
        bool handshake = (frame.ax >> 8) == 0x41;
        unsigned status = dos_disk_call(p, &frame, memory);
        if (status || !handshake)
            frame.ax = status << 8 | (frame.ax & 255);
        frame.flags = (frame.flags & ~1u) | !!status;
    } else {
        return -EINVAL;
    }
    copy(registers, (const uint8_t *)&frame, sizeof(frame));
    return 0;
}
