#!/bin/sh
set -eu

root="$(CDPATH='' cd -- "$(dirname -- "$0")/../../.." && pwd)"
build="$root/build"
version=3.7
sysroot="$build/musl-sysroot"
runtime="$(find "$sysroot/usr/lib/gcc" -name libgcc.a -print -quit)"
test -n "$runtime"
archive="$build/libx86emu-$version.tar.gz"
mkdir -p "$build"
if [ ! -f "$archive" ]; then
    curl -fLsS "https://codeload.github.com/wfeldt/libx86emu/tar.gz/refs/tags/$version" -o "$archive.download"
    mv "$archive.download" "$archive"
fi
printf '%s  %s\n' 03754aede79530baa0e862e1aad5527e9c1bd3371736b1ab5a2bc769e4a3d680 "$archive" | sha256sum -c -
tar -xf "$archive" -C "$build"
source="$build/libx86emu-$version"
clang --target=i686-unknown-linux-musl --sysroot="$sysroot" --gcc-install-dir="${runtime%/*}" \
    -I"$source/include" -I"$root/edos/include" \
    -Os -ffunction-sections -fdata-sections -fno-asynchronous-unwind-tables \
    -static -no-pie -fuse-ld=lld -Wl,--gc-sections \
    "$root/ddos/programs/dosvm.c" "$source/"*.c -o "$build/dosvm.unstripped"
llvm-strip -o "$build/dosvm" "$build/dosvm.unstripped"
