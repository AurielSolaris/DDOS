#!/bin/sh
set -eu
root="$(CDPATH='' cd -- "$(dirname -- "$0")/../../.." && pwd)"
build="$root/build"
target=i686-unknown-linux-musl
sysroot="$build/musl-sysroot"
runtime="$(find "$sysroot/usr/lib/gcc" -name libgcc.a -print -quit)"
test -n "$runtime"
mkdir -p "$build"

sh "$root/ddos/ports/ncurses/build.sh"
if [ "${1:-}" = --curses-only ]; then
    exit 0
fi

. "$root/ddos/ports/distfile.sh"
work="$build/cfdisk-$(uname -s)"
curses="$build/ncurses-$(uname -s)/curses"
mkdir -p "$work/util-linux"
cat > "$work/cc" <<EOF_CC
#!/bin/sh
exec clang --target=$target --sysroot="$sysroot" --gcc-install-dir="${runtime%/*}" -fuse-ld=lld "\$@"
EOF_CC
chmod +x "$work/cc"
export CC="$work/cc" AR=llvm-ar RANLIB=llvm-ranlib
export CFLAGS="-Os -ffunction-sections -fdata-sections -fno-asynchronous-unwind-tables" LDFLAGS="-static -no-pie -Wl,--gc-sections"
jobs=${JOBS:-8}

unpack util-linux-2.41.2 https://www.kernel.org/pub/linux/utils/util-linux/v2.41/util-linux-2.41.2.tar.xz \
    6062a1d89b571a61932e6fc0211f36060c4183568b81ee866cf363bce9f6583e

source="$build/util-linux-2.41.2"
if patch -d "$source" -p1 -R --dry-run --force -s < "$root/ddos/ports/cfdisk/cfdisk.patch" >/dev/null 2>&1; then
    :
else
    patch -d "$source" -p1 --batch --forward < "$root/ddos/ports/cfdisk/cfdisk.patch"
fi

cd "$work/util-linux"
export PKG_CONFIG_LIBDIR="$curses/lib/pkgconfig"
export CPPFLAGS="-I$curses/include/ncurses -I$curses/include"
export LDFLAGS="$LDFLAGS -L$curses/lib"
export NCURSES_CFLAGS="$CPPFLAGS" NCURSES_LIBS=-lncurses
"$build/util-linux-2.41.2/configure" --host="$target" \
    --build="$(sh "$build/util-linux-2.41.2/config/config.guess")" \
    --disable-all-programs --enable-fdisks --enable-libfdisk --enable-libblkid \
    --enable-libuuid --enable-libsmartcols --disable-shared --enable-static \
    --disable-nls --disable-widechar --without-ncursesw --with-ncurses --without-tinfo \
    --without-python --without-systemd --without-udev --without-libmagic > configure.log
make -j "$jobs" cfdisk LDFLAGS="$LDFLAGS -all-static"
llvm-strip -o "$build/cfdisk" cfdisk
"$CC" $CFLAGS $LDFLAGS -I"$source/libfdisk/src" -Ilibfdisk/src \
    "$root/ddos/programs/auto_part.c" .libs/libfdisk.a .libs/libblkid.a .libs/libuuid.a \
    .libs/libsmartcols.a .libs/libcommon.a -o auto-part
llvm-strip -o "$build/auto-part" auto-part
