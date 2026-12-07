#!/bin/sh
set -eu
root="$(CDPATH='' cd -- "$(dirname -- "$0")/../../.." && pwd)"
build="$root/build"
target=i686-unknown-linux-musl
sysroot="$build/musl-sysroot"
runtime="$(find "$sysroot/usr/lib/gcc" -name libgcc.a -print -quit)"
test -n "$runtime"
mkdir -p "$build"

. "$root/ddos/ports/distfile.sh"

work="$build/ncurses-$(uname -s)"
terminfo="$root/ddos/ports/ncurses/ddos.terminfo"
if [ -f "$work/curses/lib/libncurses.a" ] &&
   [ -f "$work/curses/include/ncurses/curses.h" ] &&
   [ ! "$terminfo" -nt "$work/curses/lib/libncurses.a" ] &&
   [ ! "$0" -nt "$work/curses/lib/libncurses.a" ]; then
    exit 0
fi

unpack ncurses-6.5 https://invisible-mirror.net/archives/ncurses/ncurses-6.5.tar.gz \
    136d91bc269a9a5785e5f9e980bc76ab57428f604ce3e5a5a90cebc767971cc6
mkdir -p "$work/ncurses" "$work/terminfo"
cat > "$work/cc" <<EOF_CC
#!/bin/sh
exec clang --target=$target --sysroot="$sysroot" --gcc-install-dir="${runtime%/*}" -fuse-ld=lld "\$@"
EOF_CC
chmod +x "$work/cc"
export CC="$work/cc" AR=llvm-ar RANLIB=llvm-ranlib
export CFLAGS="-Os -ffunction-sections -fdata-sections -fno-asynchronous-unwind-tables" LDFLAGS="-static -no-pie -Wl,--gc-sections"
jobs=${JOBS:-8}
cd "$work/ncurses"
tic -o "$work/terminfo" "$terminfo"
# The fallback generator reads the compiled terminal entry using infocmp.
TERMINFO="$work/terminfo" "$build/ncurses-6.5/configure" --host="$target" \
    --build="$(sh "$build/ncurses-6.5/config.guess")" --prefix="$work/curses" \
    --disable-widec --without-shared --with-normal --without-debug --without-ada --without-cxx \
    --without-cxx-binding --without-manpages --without-progs --without-tests \
    --disable-db-install --without-gpm --without-dlsym --without-pkg-config \
    --with-fallbacks=ddos-cfdisk --with-terminfo-dirs="$work/terminfo" > configure.log
make -C include -j "$jobs"
# Recreate the compiled fallback after the terminal description changes.
if [ "$terminfo" -nt ncurses/fallback.c ]; then
    rm -f ncurses/fallback.c
fi
TERMINFO="$work/terminfo" make -C ncurses -j "$jobs"
make -C include install
make -C ncurses install
