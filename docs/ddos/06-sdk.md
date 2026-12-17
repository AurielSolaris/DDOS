# 6. Write a native C program

Save the following as `hello.c` in the repository root. The compact SDK supplies a startup stub, a small C library and synchronous handle operations.

```c
#include <winbase.h>

int main(void)
{
    static const char message[] = "Hello from DDOS\r\n";
    DWORD written = 0;
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!WriteFile(output, message, sizeof(message) - 1, &written, 0))
        return 1;
    return written == sizeof(message) - 1 ? 0 : 2;
}
```

```sh
python build.py --app hello.c --system-image build/hello.ext2
llvm-readelf -l build/DDOSAPP.ELF
python boot.py --system-image build/hello.ext2
```

Type `RUN`. Expect the greeting and `Native exit 0`. The return value of `WriteFile` reports success. Its output parameter separately reports the count. A short write is possible even after a successful call.

## Constraints that affect real programs

The linker reserves one 4 KiB code page and one data page. The compact executable also has a one-page runtime stack. Keep large shared scratch buffers out of nested call frames. For larger programs consider [static musl](07-ports.md).

The SDK exposes EDOS operations with Windows-style names. `GetLastError` reports an EDOS error code. There is no PE loader or general Windows DLL runtime. For direct service work compare [the native gateway](../edos/11-services.md) with the [number reference](../edos/11-services.md#syscall-map).

## Native memory and math

Include `<ddos.h>` for the native API. The normal build compiles the SDK
with per-function sections so unused functions can be removed at link time.
The [MiniSkia smoke program](../../ddos/graphics/miniskia/tests/raster_smoke.c)
shows how to supply allocator callbacks to a freestanding library. Programs
larger than the compact linker limits can use a normal static i386 ELF with
the SDK startup, as in [the smoke build](../../tools/build_miniskia.py).
Neither route requires a host C runtime in the guest.

| API | Native behavior |
|---|---|
| `memcpy`, `memset`, `memmove`, `memcmp` | Byte operations including overlapping moves and unsigned lexicographic comparison. Use memcpy only for disjoint spans. |
| `malloc`, `calloc`, `free` | First-fit heap using private EDOS page mappings. 16-byte alignment, splitting and adjacent free block coalescing within a mapping. Empty mappings return to EDOS. Zero sizes return NULL. free(NULL) is safe. |
| `realloc`, `reallocarray` | Requests within capacity keep the block. Growth beyond capacity allocates before freeing, so budget for both blocks. Overflow and allocation failures return NULL and preserve the original. Resizing to zero releases the block. |
| `fabsf`, `floorf`, `ceilf`, `sqrtf` | Binary32 scalar helpers. Negative nonzero square roots return NaN and set errno to 33. |
| `sinf`, `cosf` | Radians. Fixed-point quadrant reduction and a short series on the reduced interval. No guarantee of correct rounding for every input or alternate floating-point environment support. |

The heap assumes one thread and is unsafe in asynchronous signal handlers.
Pass only live SDK allocations to free and realloc. Do not manually unmap
heap storage. Allocation failure sets errno to 12. The i386 header costs 16
bytes per block. Space comes from the same constrained image as the rest of
the application. See [EDOS memory](../edos/07-memory.md). Floating-point
helpers require working FPU context preservation. The current x86 domain
switch saves floating-point state on the FXSR/SSE-enabled path. Operation
on older CPUs without that support remains unverified.

The SDK additions are original DDOS C. For the dependency audit we inspected
the existing musl checkout at `7813e9119eb5fe681b6750b8a033a0490bca0941`,
including src/malloc/calloc.c, reallocarray.c, mallocng/malloc.c,
src/string/memcmp.c and src/math/floorf.c, sqrtf.c and sinf.c. The SDK
uses its own EDOS allocator and scalar implementations. No musl source or
tables were imported. Existing musl-based ports retain their own sysroot.

Run `python3 -m unittest tools.tests.test_sdk_libc` on Linux x86 with Clang
for a freestanding shared-object test using a bounded EDOS page mock.
The Python harness supplies math references and checks fragmentation and
allocation failure. The native guest test uses the actual EDOS services.

## Source files

[`ddos/sdk/include/winbase.h`](../../ddos/sdk/include/winbase.h) · [`ddos/sdk/include/ddos.h`](../../ddos/sdk/include/ddos.h) · [`ddos/sdk/libc.c`](../../ddos/sdk/libc.c) · [`ddos/sdk/heap.c`](../../ddos/sdk/heap.c) · [`ddos/sdk/math.c`](../../ddos/sdk/math.c) · [`ddos/sdk/crt.asm`](../../ddos/sdk/crt.asm) · [`ddos/sdk/link.ld`](../../ddos/sdk/link.ld)

---

[← Persistent disks and USB](05-storage.md) · [DDOS chapters](README.md) · [Musl and the port build system →](07-ports.md)
