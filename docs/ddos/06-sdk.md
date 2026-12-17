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

## Source files

[`ddos/sdk/include/winbase.h`](../../ddos/sdk/include/winbase.h) · [`ddos/sdk/include/ddos.h`](../../ddos/sdk/include/ddos.h) · [`ddos/sdk/libc.c`](../../ddos/sdk/libc.c) · [`ddos/sdk/crt.asm`](../../ddos/sdk/crt.asm) · [`ddos/sdk/link.ld`](../../ddos/sdk/link.ld)

---

[← Persistent disks and USB](05-storage.md) · [DDOS chapters](README.md) · [Musl and the port build system →](07-ports.md)
