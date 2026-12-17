# EDOS and DDOS documentation

Read the [EDOS kernel guide](edos/README.md) first for the boot sequence, execution model, drivers and service interfaces. Continue with the [DDOS operating system guide](ddos/README.md) to build an image, run programs and develop for those interfaces. Each guide has its own chapter index. The [project README](../README.md#documentation-and-chapters) lists both side by side.

## Follow one operation through the system

Start with the observable behavior on the left. Follow the links across a row to find the first layer that disagrees with the expected result.

| Task | DDOS entry point | EDOS implementation |
| --- | --- | --- |
| Reach the first prompt | [Select a boot mode](ddos/02-boot.md) | [BIOS](edos/03-bios.md) or [UEFI](edos/04-uefi.md) |
| Run a C program | [WriteFile example](ddos/06-sdk.md) | [Image loader](edos/06-images.md), [services](edos/11-services.md), [handles](edos/12-handles.md) |
| Bring up a shell under init | [BusyBox and runit](ddos/08-runit.md) | [Sessions](edos/08-sessions.md), [scheduler](edos/09-scheduling.md), [signals](edos/10-signals.md) |
| Save a document | [Notepad](ddos/20-files.md) | [VFS](edos/14-vfs.md), [ext2](edos/16-ext2.md), [block devices](edos/15-block.md) |
| Ping a hostname | [Lua ping](ddos/12-ping.md) | [Ethernet and DNS](edos/19-ethernet.md), [echo](edos/20-echo.md) |
| Fetch a web page | [HTTP client](ddos/13-http.md) | [TCP](edos/21-tcp.md) |
| Render into memory | [MiniSkia C API](../ddos/graphics/miniskia/API.md), [guest checks](ddos/24-testing.md#miniskia-in-edos) | [Task memory](edos/07-memory.md), [native SDK](ddos/06-sdk.md#native-memory-and-math) |
| Open a desktop window | [NanoWM](ddos/16-desktop.md), [drawing](ddos/17-presentation.md) | [Local IPC](edos/13-ipc.md), [framebuffer](edos/22-graphics.md) |
| Run a COM binary | [Assemble a DOS example](ddos/14-dos.md) | [DOS interrupt services](edos/25-dos.md) |

## Change a service

Use the [syscall map](edos/11-services.md#syscall-map) to look up the EDOS ID, Linux i386 number where applicable and migration risk. Trace the native implementation and any compatibility callers separately. A change to an SDK spelling can leave existing binaries working while breaking a source build. A numeric change can affect binaries even when all current source builds pass.

## Verify a change

Run these checks at the repository root after editing references or service tables.

```sh
python -m unittest tools.tests.test_docs
python tools/tests/syscall_map.py
```

The first check validates local Markdown targets, chapter numbering, source links and index coverage. The second compares the published mappings with the implementation. For runtime changes, use the [guest regression procedure](ddos/24-testing.md) or [package the three example programs](ddos/25-packaging.md). Record the selected firmware and image paths when reporting a failure.
