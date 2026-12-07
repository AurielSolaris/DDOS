#include "dos_internal.h"

#include "bytes.h"
#include "ext2.h"
#include "vfs.h"

enum { PROGRAM_LIMIT = 0xff00 - 0x100, LOAD_OFFSET = 0x100, LOAD_SEGMENT = 0x3010 };

static void load_psp(uint8_t *psp, const char *arguments)
{
    psp[0] = 0xcd;
    psp[1] = 0x20;
    psp[3] = 0x30;  /* First segment beyond the 64 KiB program area. */
    unsigned length = 0;
    if (*arguments)
        psp[0x81 + length++] = ' ';
    while (*arguments && length < 126)
        psp[0x81 + length++] = *arguments++;
    psp[0x80] = length;
    psp[0x81 + length] = '\r';
}

static bool program_path(const char *name, char path[134], bool *mz)
{
    unsigned i = 0;
    bool dot = false;
    if (name[0] != '/' && name[0] != '\\') {
        const char prefix[] = "/bin/";
        for (unsigned index = 0; prefix[index]; ++index)
            path[i++] = prefix[index];
    }
    for (; *name; ++name) {
        if (i == 129)
            return false;
        if (*name == '/' || *name == '\\')
            dot = false;
        else if (*name == '.')
            dot = true;
        path[i++] = *name;
    }
    if (!dot) {
        path[i++] = '.';
        path[i++] = 'C';
        path[i++] = 'O';
        path[i++] = 'M';
    } else {
        if (i < 4 || path[i - 4] != '.')
            return false;
        unsigned type = ((uint8_t)path[i - 3] | 32u) << 16 |
                        ((uint8_t)path[i - 2] | 32u) << 8 | ((uint8_t)path[i - 1] | 32u);
        if (type != 0x636f6d && type != 0x657865)
            return false;
        *mz = type == 0x657865;
    }
    path[i] = 0;
    return true;
}

static bool read_program(const struct ext2_inode *file, unsigned offset, unsigned length,
                         uint8_t *target)
{
    for (unsigned done = 0; done < length;) {
        const uint8_t *chunk;
        unsigned size;
        if (ext2_read_chunk(file, offset + done, &chunk, &size) != EXT2_OK || !size)
            return false;
        if (size > length - done)
            size = length - done;
        for (unsigned i = 0; i < size; ++i)
            target[done + i] = chunk[i];
        done += size;
    }
    return true;
}

static bool mz_load(const struct ext2_inode *file, uint8_t *memory, struct dos_start *start)
{
    const uint8_t *header;
    unsigned size;
    if (ext2_read_chunk(file, 0, &header, &size) != EXT2_OK || size < 28 ||
        read16(header) != 0x5a4d)
        return false;
    unsigned last = read16(header + 2), pages = read16(header + 4);
    unsigned relocations = read16(header + 6), header_size = read16(header + 8) * 16u;
    unsigned minimum = read16(header + 10) * 16u, reloc_offset = read16(header + 24);
    unsigned ss = read16(header + 14), sp = read16(header + 16);
    unsigned ip = read16(header + 20), cs = read16(header + 22);
    if (!pages || last > 511 || header_size < 28 || read16(header + 26) != 0 ||
        (relocations && (reloc_offset < 28 || reloc_offset + relocations * 4u > header_size)))
        return false;
    unsigned end = (pages - 1) * 512u + (last ? last : 512);
    if (end <= header_size || end > file->size)
        return false;
    unsigned bytes = end - header_size;
    unsigned required = ((bytes + 15) & ~15u) + minimum;
    if (required > PROGRAM_LIMIT || cs * 16u + ip >= bytes || sp < 6 ||
        ss * 16u + sp > PROGRAM_LIMIT || !read_program(file, header_size, bytes, memory + LOAD_OFFSET))
        return false;

    for (unsigned i = 0; i < relocations; ++i) {
        uint8_t rel[4];
        for (unsigned done = 0; done < sizeof(rel);) {
            const uint8_t *chunk;
            if (ext2_read_chunk(file, reloc_offset + i * 4u + done, &chunk, &size) != EXT2_OK || !size)
                return false;
            while (size-- && done < sizeof(rel))
                rel[done++] = *chunk++;
        }
        unsigned offset = read16(rel) + read16(rel + 2) * 16u;
        if (offset + 2 > bytes)
            return false;
        uint8_t *word = memory + LOAD_OFFSET + offset;
        write16(word, read16(word) + LOAD_SEGMENT);
    }
    *start = (struct dos_start){ip, LOAD_SEGMENT + cs, sp, LOAD_SEGMENT + ss};
    return true;
}

bool dos_load(const char *name, const char *arguments, uint8_t *memory, struct dos_start *start)
{
    char path[134];
    struct ext2_inode file;
    bool mz = false;
    if ((name[0] == 'B' || name[0] == 'b') && name[1] == ':')
        name += 2;
    if (!vfs_select(VFS_B) || !program_path(name, path, &mz) ||
        ext2_lookup_dos(EXT2_ROOT, path, &file) != EXT2_OK || file.kind != EXT2_REGULAR)
        return false;
    for (unsigned i = 0; i < DOS_MEMORY_SIZE; ++i)
        memory[i] = 0;
    *start = (struct dos_start){LOAD_OFFSET, 0x3000, 0xfffc, 0x3000};
    if (mz ? !mz_load(&file, memory, start) :
             (!file.size || file.size > PROGRAM_LIMIT ||
              !read_program(&file, 0, file.size, memory + LOAD_OFFSET)))
        return false;
    load_psp(memory, arguments);
    return true;
}
