#ifndef EDOS_INTERNAL_KERNEL_IO_FILES_H
#define EDOS_INTERNAL_KERNEL_IO_FILES_H

#include "kernel/task/context.h"

struct file {
    uint32_t inode;
    uint64_t position;
    uint32_t flags;
    enum volume volume;
    unsigned refs;
};
struct ext2_inode;

struct file *fd(struct process *p, uint32_t number);
void close_fd(struct process *p, unsigned number);
unsigned available_fd(struct process *p, unsigned start);
unsigned available_file(void);
int file_open(struct process *p, uint32_t address, uint32_t flags);
int io_read(struct process *p, uint32_t number, uint32_t address, uint32_t size);
int io_write(struct process *p, uint32_t number, uint32_t address, uint32_t size);
int seek(struct process *p, uint32_t descriptor, uint64_t offset, uint32_t result_address, unsigned whence);
int path_info(struct process *p, struct vfs_path route, struct ext2_inode *info);
int current_directory(struct process *p, uint32_t address, uint32_t size);
int make_directory(struct process *p, uint32_t path_address);
int directory_entries(struct process *p, uint32_t number, uint32_t dest, uint32_t length);
enum entry_operation { ENTRY_REMOVE, DIRECTORY_REMOVE, ENTRY_RENAME };
int change_entry(struct process *p, enum entry_operation operation,
                 uint32_t source_address, uint32_t destination_address);
int duplicate_fd(struct process *p, unsigned from, unsigned to, bool cloexec);
int file_control(struct process *p, unsigned descriptor, unsigned command, uint32_t argument);
int lock_file(struct process *p, unsigned number, unsigned operation);
int flush_file(struct process *p, unsigned number);

struct file *file_at(unsigned slot);
void stdio_attach(struct process *task);
unsigned temporary_size(void);

unsigned fd_events(const struct process *p, struct file *file);

#endif
