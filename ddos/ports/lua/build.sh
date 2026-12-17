#!/bin/sh
set -eu

root="$(CDPATH='' cd -- "$(dirname -- "$0")/../../.." && pwd)"
build="$root/build"
version=5.5.1
sysroot="$build/musl-sysroot"
runtime="$(find "$sysroot/usr/lib/gcc" -name libgcc.a -print -quit)"
test -n "$runtime"
archive="$build/lua-$version.tar.gz"
work="$build/lua-$(uname -s)"
mkdir -p "$work"
if [ ! -f "$archive" ]; then
    curl -fLsS "https://www.lua.org/ftp/lua-$version.tar.gz" -o "$archive.download"
    mv "$archive.download" "$archive"
fi
printf '%s  %s\n' 1c4b4068d67061f2a2231ad2b5422e77acea1487ea9890f6320af614f4373dce "$archive" | sha256sum -c -
source="$work/lua-$version"
tar -xzf "$archive" -C "$work"
patch --batch -d "$source" -p1 < "$root/ddos/ports/lua/lua-ddos.patch"
cp "$root/ddos/ports/lua/edos_net.c" "$source/src/edos_net.c"
make -C "$source/src" -j "${JOBS:-8}" all \
    CC="clang --target=i686-unknown-linux-musl --sysroot='$sysroot' --gcc-install-dir='${runtime%/*}' -std=gnu99" \
    AR='llvm-ar rc' RANLIB=llvm-ranlib MYOBJS=edos_net.o \
    CFLAGS="-Os -ffunction-sections -fdata-sections -fno-asynchronous-unwind-tables -DLUA_USE_POSIX -DLUA_USE_DDOS -I'$root/edos/include'" \
    MYLDFLAGS="-fuse-ld=lld -static -no-pie -Wl,--gc-sections"
for program in lua luac; do
    llvm-strip -o "$build/$program" "$source/src/$program"
done
