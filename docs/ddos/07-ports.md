# 7. Musl and the port build system

Port builds combine host tools with target headers and libraries. A compiler that produces a working host executable can still produce the wrong architecture or a binary requiring a dynamic loader.

## Rebuild one port

```sh
sh tools/setup-references.sh
sh tools/build-musl.sh
sh tools/build-lua.sh
llvm-readelf -h -l build/lua
python build.py --lua
```

The reference script creates missing pinned Git checkouts in `.ref/` and preserves existing ones. Other recipes use release archives with checksum verification. The musl recipe prepares the i386 sysroot. Linux hosts need the appropriate UAPI headers and 32-bit GCC runtime objects. The linker must be able to locate the target `libgcc.a`.

Check the ELF header for a 32-bit i386 executable. Loadable segments must fit the guest task. A program interpreter or dynamic segment causes [the loader](../edos/06-images.md) to reject it.

## Where to edit

Keep changes in `ddos/ports/` recipes, patches or adapters. Generated source directories under `build/` can be replaced by another build. Rebuild the port after editing it and rerun image packaging. The resolver checks for required outputs and can reuse them. It is not a dependency tracker for every upstream source file.

A bare `--lua` selects the bundled recipe and compiler. `--lua FILE` supplies your own interpreter. For a custom binary, verify its statically linked modules before relying on Lua ping.

## Source files

[`tools/setup-references.sh`](../../tools/setup-references.sh) · [`tools/build_features.py`](../../tools/build_features.py) · [`ddos/ports/musl/build.sh`](../../ddos/ports/musl/build.sh) · [`ddos/ports/distfile.sh`](../../ddos/ports/distfile.sh)

---

[← Write a native C program](06-sdk.md) · [DDOS chapters](README.md) · [BusyBox and runit startup →](08-runit.md)
