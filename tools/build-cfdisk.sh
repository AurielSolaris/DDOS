#!/bin/sh
set -eu
root="$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)"
build="$root/build"
target=i686-unknown-linux-musl
sysroot="$build/musl-sysroot"
runtime="$(find "$sysroot/usr/lib/gcc" -name libgcc.a -print -quit)"
test -n "$runtime"
mkdir -p "$build"

unpack() {
    name=$1 url=$2 checksum=$3
    archive="$build/${url##*/}"
    if [ ! -f "$archive" ]; then
        curl -fLsS "$url" -o "$archive.download"
        mv "$archive.download" "$archive"
    fi
    printf '%s  %s\n' "$checksum" "$archive" | sha256sum -c -
    if [ ! -f "$build/$name/configure" ]; then
        tar -xf "$archive" -C "$build"
    fi
}

unpack ncurses-6.5 https://invisible-mirror.net/archives/ncurses/ncurses-6.5.tar.gz \
    136d91bc269a9a5785e5f9e980bc76ab57428f604ce3e5a5a90cebc767971cc6
work="$build/cfdisk-$(uname -s)"
mkdir -p "$work/ncurses" "$work/util-linux" "$work/terminfo"
cat > "$work/cc" <<EOF_CC
#!/bin/sh
exec clang --target=$target --sysroot="$sysroot" --gcc-install-dir="${runtime%/*}" -fuse-ld=lld "\$@"
EOF_CC
chmod +x "$work/cc"
export CC="$work/cc" AR=llvm-ar RANLIB=llvm-ranlib
export CFLAGS="-Os -ffunction-sections -fdata-sections -fno-asynchronous-unwind-tables" LDFLAGS="-static -no-pie -Wl,--gc-sections"
jobs=${JOBS:-8}
cd "$work/ncurses"
tic -o "$work/terminfo" "$root/tools/cfdisk.terminfo"
# The fallback generator reads the compiled terminal entry using infocmp.
TERMINFO="$work/terminfo" "$build/ncurses-6.5/configure" --host="$target" \
    --build="$(sh "$build/ncurses-6.5/config.guess")" --prefix="$work/curses" \
    --disable-widec --without-shared --with-normal --without-debug --without-ada --without-cxx \
    --without-cxx-binding --without-manpages --without-progs --without-tests \
    --disable-db-install --without-gpm --without-dlsym --without-pkg-config \
    --with-fallbacks=ddos-cfdisk --with-terminfo-dirs="$work/terminfo" > configure.log
make -C include -j "$jobs"
# Recreate the compiled fallback after the terminal description changes.
if [ "$root/tools/cfdisk.terminfo" -nt ncurses/fallback.c ]; then
    rm -f ncurses/fallback.c
fi
TERMINFO="$work/terminfo" make -C ncurses -j "$jobs"
make -C include install
make -C ncurses install

if [ "${1:-}" = --curses-only ]; then
    exit 0
fi

unpack util-linux-2.41.2 https://www.kernel.org/pub/linux/utils/util-linux/v2.41/util-linux-2.41.2.tar.xz \
    6062a1d89b571a61932e6fc0211f36060c4183568b81ee866cf363bce9f6583e

source="$build/util-linux-2.41.2"
if patch -d "$source" -p1 -R --dry-run --force -s < "$root/tools/cfdisk.patch" >/dev/null 2>&1; then
    :
else
    patch -d "$source" -p1 --batch --forward < "$root/tools/cfdisk.patch"
fi

cd "$work/util-linux"
export PKG_CONFIG_LIBDIR="$work/curses/lib/pkgconfig"
export CPPFLAGS="-I$work/curses/include/ncurses -I$work/curses/include"
export LDFLAGS="$LDFLAGS -L$work/curses/lib"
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
    "$root/user/auto_part.c" .libs/libfdisk.a .libs/libblkid.a .libs/libuuid.a \
    .libs/libsmartcols.a .libs/libcommon.a -o auto-part
llvm-strip -o "$build/auto-part" auto-part
