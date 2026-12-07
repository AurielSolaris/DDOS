#!/bin/sh
set -eu

root="$(CDPATH='' cd -- "$(dirname -- "$0")/../../.." && pwd)"
reference="$root/.ref/musl"
build_dir="$root/build"
host="$(uname -s)"
revision="$(git -C "$reference" rev-parse --short HEAD)"
source_dir="$build_dir/musl-src-lf-$revision"
obj_dir="$build_dir/musl-obj-$host-$revision"
if [ ! -f "$source_dir/configure" ]; then
    mkdir -p "$source_dir"
    git -c core.autocrlf=false -c core.eol=lf -C "$reference" archive HEAD | tar -xf - -C "$source_dir"
fi
mkdir -p "$obj_dir"
cd "$obj_dir"
source="../${source_dir##*/}"
sysroot="$build_dir/musl-sysroot"
if [ "$host" = Linux ]; then
    mkdir -p "$sysroot/usr/include" "$sysroot/usr/lib/gcc"
    for headers in linux asm asm-generic; do
        if [ ! -d "$sysroot/usr/include/$headers" ] && [ -d "/usr/include/$headers" ]; then
            cp -RL "/usr/include/$headers" "$sysroot/usr/include/"
        fi
    done
    if [ -z "$(find "$sysroot/usr/lib/gcc" -type f -name libgcc.a -print -quit)" ]; then
        archive="$(gcc -m32 -print-libgcc-file-name)"
        if [ ! -f "$archive" ] || { [ "$(uname -m)" = x86_64 ] &&
           [ "$archive" = "$(gcc -print-libgcc-file-name)" ]; }; then
            printf '%s\n' 'Install GCC with 32-bit x86 runtime objects or supply an i386 sysroot.' >&2
            exit 1
        fi
        runtime="$sysroot/usr/lib/gcc/i686-unknown-linux-musl/$(gcc -dumpversion)"
        mkdir -p "$runtime"
        for file in libgcc.a libgcc_eh.a crtbegin.o crtbeginS.o crtbeginT.o crtend.o crtendS.o; do
            cp "${archive%/*}/$file" "$runtime/"
        done
    fi
fi
if command -v cygpath >/dev/null 2>&1; then
    sysroot="$(cygpath -m "$sysroot")"
fi
if [ ! -f config.mak ]; then
    CC='clang --target=i686-unknown-linux-musl -fuse-ld=lld' \
        AR=llvm-ar RANLIB=llvm-ranlib \
        sh "$source/configure" --target=i686-unknown-linux-musl --disable-shared \
        --prefix=/usr --syslibdir=/lib
fi
# Match the RPL of the kernel's DPL-2 TLS descriptor.
tls_source="$source/src/thread/i386/__set_thread_area.s"
grep -q 'leal 3(,%edx,8),%edx' "$tls_source"
sed 's/leal 3(,%edx,8),%edx/leal 2(,%edx,8),%edx/' "$tls_source" > ddos-thread-area.s
# GNU make writes the archive response file before spawning the archiver.
# This also works with Windows' shorter process command line limit.
cat > archive.mk <<'MAKE'
lib/libc.a:
	$(file >archive.rsp,$(AOBJS))
	llvm-ar rc $@ @archive.rsp
	llvm-ranlib $@
obj/src/thread/i386/__set_thread_area.lo: ddos-thread-area.s
	$(CC) $(CFLAGS_ALL) -c -o $@ $<
MAKE
make -j 8 -f "$source/Makefile" -f archive.mk AR=llvm-ar RANLIB=llvm-ranlib
make -f "$source/Makefile" -f archive.mk AR=llvm-ar RANLIB=llvm-ranlib \
    DESTDIR="$sysroot" install