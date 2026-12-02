#include "internal.h"

#include "bytes.h"

enum { BLOCK = 1024, SUPER = 1, GROUP = 2, INODE_SIZE = 128,
       DIRECT = 12, FANOUT = BLOCK / 4 };

#define EXT2_WORKSPACE __attribute__((section(".fs_workspace")))
static uint8_t super[BLOCK] EXT2_WORKSPACE;
static uint8_t group[BLOCK] EXT2_WORKSPACE;
static uint8_t block_bits[BLOCK] EXT2_WORKSPACE;
static uint8_t inode_bits[BLOCK] EXT2_WORKSPACE;
static uint8_t contents[BLOCK] EXT2_WORKSPACE;
static uint32_t cached_group, pending[3];
static unsigned pending_count, cached_free;
static bool blocks_dirty;

struct allocation_group {
    uint32_t descriptor, start, end, bitmap, inode_bitmap, first_data;
    unsigned offset;
};

static struct allocation_group block_layout;

static unsigned record_size(unsigned name)
{
    return (8 + name + 3) & ~3u;
}

static void dirent(uint8_t *entry, uint32_t inode, unsigned size,
                   const char *name, unsigned length, bool directory)
{
    write32(entry, inode);
    write16(entry + 4, size);
    entry[6] = length;
    entry[7] = directory ? 2 : 1;
    for (unsigned i = 0; i < length; ++i)
        entry[8 + i] = name[i];
}

static bool used(const uint8_t *bitmap, unsigned index)
{
    return (bitmap[index / 8] & (1u << (index % 8))) != 0;
}

static unsigned find_free(const uint8_t *bitmap, unsigned first, unsigned count)
{
    for (unsigned i = first; i < count; ++i) {
        if (bitmap[i / 8] == 0xff) {
            i |= 7;
            continue;
        }
        if (!used(bitmap, i))
            return i + 1;
    }
    return 0;
}

static bool separator(char c)
{
    return c == '/' || c == '\\';
}

struct dir_slot {
    unsigned offset, old_size, used_size;
    uint32_t block;
    bool fresh;
};

static uint32_t claim_block(unsigned preferred, int *delta);
static bool allocated_block(uint32_t block);
static bool commit_claims(void);
static void clear_block(uint8_t *buffer);

static enum ext2_result find_slot(const struct ext2_inode *parent,
                                  unsigned length, struct dir_slot *slot, int *delta)
{
    if (parent->kind != EXT2_DIRECTORY || parent->size % BLOCK)
        return EXT2_INVALID;
    if (parent->flags & EXT2_INDEXED)
        return EXT2_READ_ONLY;
    for (uint32_t logical = 0; logical < parent->size / BLOCK; ++logical) {
        uint32_t block;
        if (!ext2_map_block(parent, logical, &block) || !allocated_block(block) || !ext2_read_block(block, contents))
            return EXT2_IO;
        for (unsigned offset = 0; offset < BLOCK;) {
            unsigned size, name;
            uint8_t *entry = contents + offset;
            if (!ext2_dir_record(entry, BLOCK - offset, &size, &name))
                return EXT2_IO;
            unsigned occupied = read32(entry) ? record_size(name) : 0;
            if (size - occupied >= record_size(length)) {
                slot->offset = offset;
                slot->old_size = size;
                slot->used_size = occupied;
                slot->block = block;
                slot->fresh = false;
                return EXT2_OK;
            }
            offset += size;
        }
    }
    if (parent->size / BLOCK >= DIRECT)
        return EXT2_FULL;
    uint32_t block = claim_block((parent->number - 1) / ext2_volume.inodes_per_group, delta);
    if (!block)
        return EXT2_FULL;
    *slot = (struct dir_slot){0, BLOCK, 0, block, true};
    return EXT2_OK;
}

static bool publish_entry(const struct ext2_inode *parent, const struct dir_slot *slot,
                          uint32_t number, const char *name, unsigned length, bool directory)
{
    if (slot->fresh) {
        uint32_t table;
        unsigned offset;
        if (!ext2_inode_location(parent->number, &table, &offset) || !ext2_read_block(table, contents))
            return false;
        uint8_t *inode = contents + offset;
        write32(inode + 40 + parent->size / BLOCK * 4, slot->block);
        write32(inode + 4, parent->size + BLOCK);
        write32(inode + 28, read32(inode + 28) + 2);
        if (!ext2_write_block(table, contents))
            return false;
        clear_block(contents);
    } else if (!ext2_read_block(slot->block, contents)) {
        return false;
    }
    uint8_t *entry = contents + slot->offset;
    if (slot->used_size)
        write16(entry + 4, slot->used_size);
    dirent(entry + slot->used_size, number, slot->old_size - slot->used_size, name, length, directory);
    return ext2_write_block(slot->block, contents);
}

static bool store_inode(uint32_t number, uint32_t block, unsigned size, bool directory)
{
    uint32_t table;
    unsigned offset;
    if (!ext2_inode_location(number, &table, &offset) || !ext2_read_block(table, contents))
        return false;
    uint8_t *inode = contents + offset;
    for (unsigned i = 0; i < INODE_SIZE; ++i)
        inode[i] = 0;
    write16(inode, directory ? 0x41ed : 0x81a4);
    write32(inode + 4, size);
    write16(inode + 26, directory ? 2 : 1);
    write32(inode + 28, block ? 2 : 0);
    write32(inode + 40, block);
    return ext2_write_block(table, contents);
}

static bool adjust_links(uint32_t number, int delta)
{
    uint32_t table;
    unsigned offset;
    if (!ext2_inode_location(number, &table, &offset) || !ext2_read_block(table, contents))
        return false;
    uint8_t *links = contents + offset + 26;
    unsigned count = read16(links);
    if ((int)count + delta < 1 || (int)count + delta > 0xffff)
        return false;
    write16(links, count + delta);
    return ext2_write_block(table, contents);
}

static bool backup_group(unsigned index)
{
    if (index <= 1 || !ext2_volume.sparse_super)
        return true;
    for (unsigned base = 3; base <= 7; base += 2) {
        unsigned power = index;
        while (power % base == 0)
            power /= base;
        if (power == 1)
            return true;
    }
    return false;
}

/* Writable DDOS volumes put each bitmap and inode table inside its group. */
static bool read_group(unsigned index, struct allocation_group *layout)
{
    if (index >= ext2_volume.groups)
        return false;
    enum { DESCRIPTORS = BLOCK / 32 };
    layout->descriptor = GROUP + index / DESCRIPTORS;
    layout->offset = index % DESCRIPTORS * 32;
    layout->start = 1 + index * ext2_volume.blocks_per_group;
    layout->end = layout->start + ext2_volume.blocks_per_group;
    if (layout->end > ext2_volume.blocks)
        layout->end = ext2_volume.blocks;
    layout->bitmap = layout->start;
    if (backup_group(index))
        layout->bitmap += 1 + (ext2_volume.groups + DESCRIPTORS - 1) / DESCRIPTORS;
    layout->inode_bitmap = layout->bitmap + 1;
    layout->first_data = layout->bitmap + 2 + (ext2_volume.inodes_per_group + 7) / 8;
    if (layout->first_data > layout->end || !ext2_read_block(layout->descriptor, group))
        return false;
    const uint8_t *descriptor = group + layout->offset;
    return read32(descriptor) == layout->bitmap &&
           read32(descriptor + 4) == layout->inode_bitmap &&
           read32(descriptor + 8) == layout->bitmap + 2;
}

static bool load_allocation(void)
{
    cached_group = UINT32_MAX;
    pending_count = 0;
    blocks_dirty = false;
    return ext2_read_block(SUPER, super);
}

static bool flush_blocks(void)
{
    if (!blocks_dirty)
        return true;
    struct allocation_group layout;
    if (!read_group(cached_group, &layout))
        return false;
    write16(group + layout.offset + 12, cached_free);
    if (!ext2_write_block(layout.bitmap, block_bits) || !ext2_write_block(layout.descriptor, group))
        return false;
    blocks_dirty = false;
    return true;
}

static uint32_t find_inode(unsigned preferred)
{
    if (!read32(super + 16))
        return 0;
    for (unsigned step = 0; step < ext2_volume.groups; ++step) {
        unsigned index = (preferred + step) % ext2_volume.groups;
        struct allocation_group layout;
        if (!read_group(index, &layout))
            return 0;
        if (!read16(group + layout.offset + 14))
            continue;
        if (!ext2_read_block(layout.inode_bitmap, inode_bits))
            return 0;
        unsigned start = index * ext2_volume.inodes_per_group;
        unsigned count = ext2_volume.inodes - start;
        if (count > ext2_volume.inodes_per_group)
            count = ext2_volume.inodes_per_group;
        unsigned local = find_free(inode_bits, index ? 0 : 10, count);
        if (local)
            return start + local;
    }
    return 0;
}

static bool update_inode_bitmap(uint32_t number, bool claim, bool directory)
{
    unsigned index = (number - 1) / ext2_volume.inodes_per_group;
    unsigned bit = (number - 1) % ext2_volume.inodes_per_group;
    struct allocation_group layout;
    if (!read_group(index, &layout) || !ext2_read_block(layout.inode_bitmap, inode_bits) ||
        used(inode_bits, bit) == claim)
        return false;
    uint8_t *descriptor = group + layout.offset;
    unsigned free = read16(descriptor + 14), directories = read16(descriptor + 16);
    if ((claim && (!free || !read32(super + 16))) ||
        (!claim && directory && !directories))
        return false;
    inode_bits[bit / 8] ^= 1u << (bit % 8);
    int delta = claim ? -1 : 1;
    write32(super + 16, read32(super + 16) + delta);
    write16(descriptor + 14, free + delta);
    if (directory)
        write16(descriptor + 16, directories - delta);
    return ext2_write_block(layout.inode_bitmap, inode_bits) &&
           ext2_write_block(layout.descriptor, group);
}

static bool begin_write(void)
{
    /* Recovery tools can detect an interrupted metadata update. */
    write16(super + 58, 0);
    ext2_volume.writable = false;
    return ext2_write_block(SUPER, super) && block_flush(ext2_volume.device);
}

static bool finish_write(void)
{
    if (!flush_blocks() || !block_flush(ext2_volume.device))
        return false;
    write16(super + 58, EXT2_VALID);
    ext2_volume.writable = ext2_write_block(SUPER, super) && block_flush(ext2_volume.device);
    return ext2_volume.writable;
}

static enum ext2_result split_path(uint32_t cwd, const char *path, bool trailing,
                                   struct ext2_inode *parent, char name[256], unsigned *length)
{

    const char *end = path;
    while (*end)
        ++end;
    while (end > path && separator(end[-1]) && trailing)
        --end;
    const char *start = end;
    while (start > path && !separator(start[-1]))
        --start;
    unsigned prefix = start - path, bytes = end - start;
    if (!bytes || bytes > 255 || prefix > 255 ||
        (bytes == 1 && start[0] == '.') ||
        (bytes == 2 && start[0] == '.' && start[1] == '.'))
        return EXT2_INVALID;
    for (unsigned i = 0; i < prefix; ++i)
        name[i] = path[i];
    name[prefix] = 0;
    enum ext2_result result = ext2_lookup(cwd, name, parent);
    if (result != EXT2_OK)
        return result;
    if (parent->kind != EXT2_DIRECTORY)
        return EXT2_INVALID;
    if (parent->flags & EXT2_INDEXED)
        return EXT2_READ_ONLY;
    for (unsigned i = 0; i < bytes; ++i)
        name[i] = start[i];
    name[bytes] = 0;
    *length = bytes;
    return EXT2_OK;
}

enum ext2_result ext2_create(uint32_t cwd, const char *path, const uint8_t *source,
                            unsigned size, bool directory)
{
    if (!ext2_writable())
        return EXT2_READ_ONLY;
    if (size > BLOCK || !*path)
        return EXT2_INVALID;
    struct ext2_inode parent, existing;
    char name[256];
    unsigned length;
    enum ext2_result result = split_path(cwd, path, directory, &parent, name, &length);
    if (result != EXT2_OK)
        return result;
    result = ext2_lookup(parent.number, name, &existing);
    if (result != EXT2_MISSING)
        return result == EXT2_OK ? EXT2_EXISTS : result;

    if (!load_allocation())
        return EXT2_IO;

    struct dir_slot slot;
    int delta = 0;
    result = find_slot(&parent, length, &slot, &delta);
    if (result != EXT2_OK)
        return result;
    unsigned preferred = (parent.number - 1) / ext2_volume.inodes_per_group;
    unsigned inode = find_inode(preferred);
    bool needs_block = directory || size;
    unsigned block = needs_block ? claim_block(preferred, &delta) : 0;
    if (!inode || (needs_block && !block))
        return EXT2_FULL;

    if (!begin_write())
        return EXT2_IO;

    if (needs_block) {
        for (unsigned i = 0; i < BLOCK; ++i)
            contents[i] = 0;
        if (directory) {
            dirent(contents, inode, 12, ".", 1, true);
            dirent(contents + 12, parent.number, BLOCK - 12, "..", 2, true);
            size = BLOCK;
        } else {
            for (unsigned i = 0; i < size; ++i)
                contents[i] = source[i];
        }
        if (!ext2_write_block(block, contents))
            return EXT2_IO;
    }

    if (!commit_claims() || !store_inode(inode, block, size, directory) ||
        !update_inode_bitmap(inode, true, directory) ||
        (directory && !adjust_links(parent.number, 1)) ||
        !publish_entry(&parent, &slot, inode, name, length, directory))
        return EXT2_IO;
    return finish_write() ? EXT2_OK : EXT2_IO;
}



static uint8_t pointers[2][BLOCK] EXT2_WORKSPACE;

static bool select_block_group(unsigned index, struct allocation_group *layout)
{
    if (index != cached_group) {
        if (!flush_blocks() || !read_group(index, &block_layout))
            return false;
        cached_group = UINT32_MAX;
        if (!ext2_read_block(block_layout.bitmap, block_bits))
            return false;
        cached_free = read16(group + block_layout.offset + 12);
        cached_group = index;
    }
    *layout = block_layout;
    return true;
}

static bool block_bit(uint32_t block, unsigned *bit)
{
    if (!block || block >= ext2_volume.blocks)
        return false;
    unsigned index = (block - 1) / ext2_volume.blocks_per_group;
    struct allocation_group layout;
    if (!select_block_group(index, &layout) || block < layout.first_data)
        return false;
    *bit = block - layout.start;
    return true;
}

static bool allocated_block(uint32_t block)
{
    unsigned bit;
    return block_bit(block, &bit) && used(block_bits, bit);
}

static uint32_t claim_block(unsigned preferred, int *delta)
{
    if (pending_count == sizeof(pending) / sizeof(pending[0]) ||
        read32(super + 12) <= pending_count)
        return 0;
    for (unsigned step = 0; step < ext2_volume.groups; ++step) {
        unsigned index = (preferred + step) % ext2_volume.groups;
        struct allocation_group layout;
        if (!read_group(index, &layout))
            return 0;
        if (!read16(group + layout.offset + 12))
            continue;
        if (!select_block_group(index, &layout))
            return 0;
        for (unsigned first = layout.first_data - layout.start; first < layout.end - layout.start;) {
            unsigned local = find_free(block_bits, first, layout.end - layout.start);
            if (!local)
                break;
            uint32_t block = layout.start + local - 1;
            bool reserved = false;
            for (unsigned i = 0; i < pending_count; ++i)
                reserved |= pending[i] == block;
            if (!reserved) {
                pending[pending_count++] = block;
                --*delta;
                return block;
            }
            first = local;
        }
    }
    return 0;
}

static bool change_block(uint32_t block, bool claim)
{
    unsigned bit;
    if (!block_bit(block, &bit) || used(block_bits, bit) == claim)
        return false;
    if ((claim && (!cached_free || !read32(super + 12))) ||
        (!claim && cached_free >= block_layout.end - block_layout.first_data))
        return false;
    block_bits[bit / 8] ^= 1u << (bit % 8);
    blocks_dirty = true;
    int delta = claim ? -1 : 1;
    cached_free += delta;
    write32(super + 12, read32(super + 12) + delta);
    return true;
}

static bool free_block(uint32_t block, int *delta)
{
    if (!change_block(block, false))
        return false;
    ++*delta;
    return true;
}

static bool commit_claims(void)
{
    for (unsigned i = 0; i < pending_count; ++i) {
        if (!change_block(pending[i], true))
            return false;
    }
    return flush_blocks();
}

static void clear_block(uint8_t *buffer)
{
    for (unsigned i = 0; i < BLOCK; ++i)
        buffer[i] = 0;
}

/* Release all descendants at or beyond the first logical block to discard. */
static bool prune(uint8_t *link, unsigned level, unsigned first, unsigned keep, int *delta)
{
    uint32_t block = read32(link);
    unsigned span = level == 2 ? FANOUT * FANOUT : level == 1 ? FANOUT : 1;
    if (!block || first + span <= keep)
        return true;
    if (!allocated_block(block))
        return false;
    if (level) {
        uint8_t *table = pointers[level - 1];
        if (!ext2_read_block(block, table))
            return false;
        bool live = false;
        for (unsigned i = 0; i < FANOUT; ++i) {
            uint8_t *child = table + i * 4;
            if (!prune(child, level - 1, first + i * (span / FANOUT), keep, delta))
                return false;
            live |= read32(child) != 0;
        }
        if (live)
            return ext2_write_block(block, table);
    }
    write32(link, 0);
    return free_block(block, delta);
}

enum ext2_result ext2_write_chunk(const struct ext2_inode *file, uint32_t position,
                                  const uint8_t *source, unsigned size)
{
    if (!ext2_writable())
        return EXT2_READ_ONLY;
    if (file->kind != EXT2_REGULAR || !(file->mode & 0222) || file->flags ||
        file->size > EXT2_WRITE_LIMIT || file->block[14])
        return EXT2_INVALID;
    if (position > EXT2_WRITE_LIMIT || size > EXT2_WRITE_LIMIT - position)
        return EXT2_FULL;
    if (size > BLOCK - position % BLOCK)
        return EXT2_INVALID;
    if (!load_allocation())
        return EXT2_IO;

    uint8_t inode_contents[BLOCK];
    uint32_t table;
    unsigned offset;
    if (!ext2_inode_location(file->number, &table, &offset) ||
        !ext2_read_block(table, inode_contents))
        return EXT2_IO;
    uint8_t *inode = inode_contents + offset;
    if (read32(inode + 104))
        return EXT2_INVALID;

    uint32_t new_size = position + size;
    unsigned index = position / BLOCK;
    uint32_t changed_block = 0;
    uint32_t tables[2];
    unsigned levels = 0;
    int delta = 0;
    unsigned preferred = (file->number - 1) / ext2_volume.inodes_per_group;
    if (size) {
        if (new_size < file->size)
            new_size = file->size;
        uint8_t *link;
        if (index >= DIRECT) {
            index -= DIRECT;
            unsigned level = index < FANOUT ? 1 : 2;
            if (level == 2)
                index -= FANOUT;
            link = inode + 40 + (DIRECT + level - 1) * 4;
            for (; level; --level) {
                uint8_t *entries = pointers[levels];
                uint32_t block = read32(link);
                if (block) {
                    if (!allocated_block(block) || !ext2_read_block(block, entries))
                        return EXT2_IO;
                } else {
                    block = claim_block(preferred, &delta);
                    if (!block)
                        return EXT2_FULL;
                    clear_block(entries);
                    write32(link, block);
                }
                tables[levels++] = block;
                unsigned slot = level == 2 ? index / FANOUT : index % FANOUT;
                link = entries + slot * 4;
            }
        } else {
            link = inode + 40 + index * 4;
        }
        changed_block = read32(link);
        if (changed_block) {
            if (!allocated_block(changed_block) || !ext2_read_block(changed_block, contents))
                return EXT2_IO;
        } else {
            changed_block = claim_block(preferred, &delta);
            if (!changed_block)
                return EXT2_FULL;
            clear_block(contents);
            write32(link, changed_block);
        }
        for (unsigned i = 0; i < size; ++i)
            contents[position % BLOCK + i] = source[i];
    } else if (new_size < file->size && position % BLOCK) {
        if (!ext2_map_block(file, index, &changed_block))
            return EXT2_IO;
        if (changed_block) {
            if (!allocated_block(changed_block) || !ext2_read_block(changed_block, contents))
                return EXT2_IO;
            for (unsigned i = position % BLOCK; i < BLOCK; ++i)
                contents[i] = 0;
        }
    }

    if (!begin_write())
        return EXT2_IO;
    if (changed_block && !ext2_write_block(changed_block, contents))
        return EXT2_IO;
    while (levels) {
        --levels;
        if (!ext2_write_block(tables[levels], pointers[levels]))
            return EXT2_IO;
    }
    if (!size && new_size < file->size) {
        unsigned keep = (new_size + BLOCK - 1) / BLOCK;
        for (unsigned i = 0; i < DIRECT; ++i) {
            if (!prune(inode + 40 + i * 4, 0, i, keep, &delta))
                return EXT2_IO;
        }
        if (!prune(inode + 88, 1, DIRECT, keep, &delta) ||
            !prune(inode + 92, 2, DIRECT + FANOUT, keep, &delta))
            return EXT2_IO;
    }
    uint32_t sectors = read32(inode + 28);
    if (delta > 0 && sectors < (unsigned)delta * 2)
        return EXT2_IO;
    write32(inode + 4, new_size);
    write32(inode + 28, sectors - delta * 2);
    if (!commit_claims() || !ext2_write_block(table, inode_contents))
        return EXT2_IO;
    return finish_write() ? EXT2_OK : EXT2_IO;
}

static enum ext2_result locate_entry(const struct ext2_inode *parent, const char *name,
                                      unsigned length, uint32_t *block, unsigned *offset)
{
    if (parent->size % BLOCK)
        return EXT2_IO;
    for (unsigned i = 0; i < parent->size / BLOCK; ++i) {
        if (!ext2_map_block(parent, i, block) || !allocated_block(*block) ||
            !ext2_read_block(*block, contents))
            return EXT2_IO;
        for (unsigned at = 0; at < BLOCK;) {
            const uint8_t *entry = contents + at;
            unsigned bytes, record;
            if (!ext2_dir_record(entry, BLOCK - at, &record, &bytes))
                return EXT2_IO;
            if (read32(entry) && bytes == length) {
                unsigned j = 0;
                while (j < length && entry[8 + j] == (uint8_t)name[j])
                    ++j;
                if (j == length) {
                    *offset = at;
                    return EXT2_OK;
                }
            }
            at += record;
        }
    }
    return EXT2_MISSING;
}

enum ext2_result ext2_remove(uint32_t cwd, const char *path, bool directory)
{
    if (!ext2_writable())
        return EXT2_READ_ONLY;
    struct ext2_inode parent, item;
    char name[256];
    unsigned length;
    enum ext2_result result = split_path(cwd, path, directory, &parent, name, &length);
    if (result != EXT2_OK)
        return result;
    result = ext2_lookup(parent.number, name, &item);
    if (result != EXT2_OK)
        return result;
    if (item.kind != (directory ? EXT2_DIRECTORY : EXT2_REGULAR))
        return EXT2_WRONG_TYPE;
    if (item.number <= 10 || item.flags || item.block[14])
        return EXT2_INVALID;
    if (directory) {
        uint32_t position = 0;
        struct ext2_inode child;
        char label[256];
        while ((result = ext2_next(&item, &position, label, &child)) == EXT2_OK) {
            if (!(label[0] == '.' && (!label[1] || (label[1] == '.' && !label[2]))))
                return EXT2_NOT_EMPTY;
        }
        if (result != EXT2_MISSING)
            return result;
    }
    struct allocation_group inode_group;
    unsigned inode_index = (item.number - 1) / ext2_volume.inodes_per_group;
    unsigned inode_bit = (item.number - 1) % ext2_volume.inodes_per_group;
    if (!load_allocation() || !read_group(inode_index, &inode_group) ||
        !ext2_read_block(inode_group.inode_bitmap, inode_bits) || !used(inode_bits, inode_bit))
        return EXT2_IO;
    uint32_t table, entry_block;
    unsigned offset, entry_offset;
    uint8_t inode_contents[BLOCK];
    if (!ext2_inode_location(item.number, &table, &offset) ||
        !ext2_read_block(table, inode_contents))
        return EXT2_IO;
    uint8_t *inode = inode_contents + offset;
    if (read32(inode + 104))
        return EXT2_INVALID;
    result = locate_entry(&parent, name, length, &entry_block, &entry_offset);
    if (result != EXT2_OK)
        return result;
    unsigned links = read16(inode + 26);
    if (!links || (directory && links != 2))
        return EXT2_IO;
    if (!begin_write())
        return EXT2_IO;
    write32(contents + entry_offset, 0);
    if (!ext2_write_block(entry_block, contents))
        return EXT2_IO;
    if (!directory && links > 1) {
        write16(inode + 26, links - 1);
        return ext2_write_block(table, inode_contents) && finish_write() ? EXT2_OK : EXT2_IO;
    }
    int delta = 0;
    for (unsigned i = 0; i < DIRECT; ++i) {
        if (!prune(inode + 40 + i * 4, 0, i, 0, &delta))
            return EXT2_IO;
    }
    if (!prune(inode + 88, 1, DIRECT, 0, &delta) ||
        !prune(inode + 92, 2, DIRECT + FANOUT, 0, &delta))
        return EXT2_IO;
    for (unsigned i = 0; i < INODE_SIZE; ++i)
        inode[i] = 0;
    if (!ext2_write_block(table, inode_contents) ||
        !update_inode_bitmap(item.number, false, directory))
        return EXT2_IO;
    if (directory && !adjust_links(parent.number, -1))
        return EXT2_IO;
    return finish_write() ? EXT2_OK : EXT2_IO;
}

enum ext2_result ext2_rename(uint32_t cwd, const char *old, uint32_t new_cwd, const char *path)
{
    if (!ext2_writable())
        return EXT2_READ_ONLY;
    struct ext2_inode from, to, item, existing;
    char old_name[256], name[256];
    unsigned old_length, length;
    enum ext2_result result = split_path(cwd, old, true, &from, old_name, &old_length);
    if (result != EXT2_OK)
        return result;
    result = ext2_lookup(from.number, old_name, &item);
    if (result != EXT2_OK)
        return result;
    bool directory = item.kind == EXT2_DIRECTORY;
    if ((!directory && item.kind != EXT2_REGULAR) || item.flags || item.number <= 10)
        return EXT2_INVALID;
    result = split_path(new_cwd, path, directory, &to, name, &length);
    if (result != EXT2_OK)
        return result;
    result = ext2_lookup(to.number, name, &existing);
    if (result == EXT2_OK)
        return existing.number == item.number ? EXT2_OK : EXT2_EXISTS;
    if (result != EXT2_MISSING)
        return result;
    bool change_parent = directory && from.number != to.number;
    if (change_parent) {
        struct ext2_inode ancestor = to;
        unsigned budget = ext2_volume.inodes;
        while (ancestor.number != EXT2_ROOT) {
            if (ancestor.number == item.number)
                return EXT2_INVALID;
            if (!budget-- || ext2_lookup(ancestor.number, "..", &ancestor) != EXT2_OK)
                return EXT2_IO;
        }
    }
    if (!load_allocation())
        return EXT2_IO;
    uint32_t old_block, parent_block = 0;
    unsigned old_offset, parent_offset = 0;
    if (change_parent && locate_entry(&item, "..", 2, &parent_block, &parent_offset) != EXT2_OK)
        return EXT2_IO;
    result = locate_entry(&from, old_name, old_length, &old_block, &old_offset);
    if (result != EXT2_OK)
        return result;
    if (from.number == to.number && record_size(length) <= read16(contents + old_offset + 4)) {
        unsigned record = read16(contents + old_offset + 4);
        if (!begin_write())
            return EXT2_IO;
        dirent(contents + old_offset, item.number, record, name, length, directory);
        return ext2_write_block(old_block, contents) && finish_write() ? EXT2_OK : EXT2_IO;
    }
    struct dir_slot slot;
    int delta = 0;
    result = find_slot(&to, length, &slot, &delta);
    if (result != EXT2_OK)
        return result;
    if (!begin_write())
        return EXT2_IO;
    if (!commit_claims() || !publish_entry(&to, &slot, item.number, name, length, directory) ||
        !ext2_read_block(old_block, contents))
        return EXT2_IO;
    write32(contents + old_offset, 0);
    if (!ext2_write_block(old_block, contents))
        return EXT2_IO;
    if (change_parent) {
        if (!ext2_read_block(parent_block, contents))
            return EXT2_IO;
        write32(contents + parent_offset, to.number);
        if (!ext2_write_block(parent_block, contents) || !adjust_links(from.number, -1) ||
            !adjust_links(to.number, 1))
            return EXT2_IO;
    }
    return finish_write() ? EXT2_OK : EXT2_IO;
}
