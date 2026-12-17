# 7. Task memory, heap and mappings

The native arena is reserved at boot. Increasing QEMU RAM changes the reported machine size, but task geometry still comes from `x86_domains.h`. With 4 KiB pages, an ordinary slot has 384 pages (1.5 MiB) and the desktop server has a separate 512-page image (2 MiB). The arena also includes staging and 48 metadata pages.

## Validate a buffer

Suppose a service writes eight bytes starting four bytes before a page boundary. Validating just the starting address would miss a read-only second page. `task_user_span` first checks the offset and remaining address space, then checks each touched page. A write requires both presence and write access. Zero-length spans take a separate path. Check the returned pointer before copying anything.

## Allocation directions

`set_brk` grows the heap upward. Private anonymous `mmap2` scans downward from the mapping ceiling for consecutive free pages. The reserved state used by a no-access guard is distinct from free space. `protect_pages` validates the entire range before changing permissions.

| Result | First check |
| --- | --- |
| `EINVAL` | Alignment, flags, protection bits and length |
| `ENOMEM` | Available contiguous pages or an unallocated protection target |
| `EFAULT` | The caller's pointer, permissions and span |

The shared framebuffer has separate mapping rules. For a regression check, follow the protection and unmapping assertions in [native_runtime.c](../../tools/tests/native_runtime.c).

## Source files

[`edos/kernel/mm/user_memory.c`](../../edos/kernel/mm/user_memory.c) · [`edos/kernel/task/session_storage.h`](../../edos/kernel/task/session_storage.h) · [`src/include/x86_domains.h`](../../src/include/x86_domains.h) · [`src/arch/x86/domains.c`](../../src/arch/x86/domains.c)

---

[← ELF loading and interpreter scripts](06-images.md) · [EDOS chapters](README.md) · [Sessions, processes and descriptors →](08-sessions.md)
