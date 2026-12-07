#!/bin/sh
set -eu

root="$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)"
build="$root/build"
reference="$root/.ref/htop"
sysroot="$build/musl-sysroot"
version="$(git -C "$reference" rev-parse --short HEAD)"
runtime="$(find "$sysroot/usr/lib/gcc" -name libgcc.a -print -quit)"
test -n "$runtime"
work="$build/htop-$(uname -s)-$version"
curses="$build/cfdisk-$(uname -s)/curses"
if [ ! -f "$curses/lib/libncurses.a" ] || [ "$root/tools/cfdisk.terminfo" -nt "$curses/lib/libncurses.a" ]; then
    sh "$root/tools/build-cfdisk.sh" --curses-only
fi
mkdir -p "$work"
git -C "$reference" archive HEAD | tar -xf - -C "$work"
python3 "$root/tools/htop/prepare.py" "$work"
cp "$root/user/process_status.c" "$root/user/compat/bsd_process.c" "$work/ddos/"

cd "$work"
sh ./autogen.sh
export CC="clang --target=i686-unknown-linux-musl --sysroot=$sysroot --gcc-install-dir=${runtime%/*} -fuse-ld=lld"
export CFLAGS="-Os -ffunction-sections -fdata-sections -fno-asynchronous-unwind-tables"
export CPPFLAGS="-I$root/src/include -I$root/user/compat"
export LDFLAGS="-static -no-pie -Wl,--gc-sections"
export CURSES_CFLAGS="-I$curses/include -I$curses/include/ncurses"
export CURSES_LIBS="-L$curses/lib -lncurses"
./configure --host=i686-unknown-linux-musl --build="$(CC_FOR_BUILD=cc sh build-aux/config.guess)" \
    --enable-ddos --enable-static --disable-unicode --disable-affinity \
    --disable-sensors --disable-capabilities --disable-delayacct
make -j "${JOBS:-8}" htop
llvm-strip -o "$build/htop" htop
