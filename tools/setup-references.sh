#!/bin/sh
set -eu

case "${1-}" in
    ""|--skia-only) ;;
    *) echo "Usage: $0 [--skia-only]" >&2; exit 2 ;;
esac

root="$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)"
mkdir -p "$root/.ref"
cd "$root/.ref"

while read -r name url revision; do
    # Keep the large audit checkout out of normal port builds.
    case "${1-}:$name" in
        --skia-only:skia) ;;
        --skia-only:*|:skia) continue ;;
    esac
    if [ -e "$name" ]; then
        if [ ! -d "$name/.git" ] && [ ! -f "$name/.git" ]; then
            printf '%s\n' ".ref/$name exists and is not a Git checkout" >&2
            exit 1
        fi
        head="$(git -C "$name" rev-parse --verify HEAD)"
        if [ "$name" = skia ] && [ "$head" != "$revision" ]; then
            echo ".ref/skia is at $head, expected $revision" >&2
            exit 1
        fi
        echo "$head"
        continue
    fi
    checkout="$(mktemp -d "./.$name.XXXXXXXX")"
    trap 'rm -rf -- "$checkout"' EXIT
    git init -q "$checkout"
    git -C "$checkout" remote add origin "$url"
    git -C "$checkout" fetch --depth 1 origin "$revision"
    git -C "$checkout" -c core.autocrlf=false checkout --detach FETCH_HEAD
    mv -- "$checkout" "$name"
    trap - EXIT
done <<'REFERENCES'
MS-DOS https://github.com/microsoft/MS-DOS.git 2d04cacc5322951f187bb17e017c12920ac8ebe2
busybox https://github.com/vda-linux/busybox_mirror.git 1a64f6a20aaf6ea4dbba68bbfa8cc1ab7e5c57c4
freetype https://github.com/freetype/freetype.git 0a0221a1347e2f1e07c395263540026e9a0aa7c7
htop https://github.com/htop-dev/htop.git 20882b8ef8271fb49ea0eb74bbfd484e9b0a11d8
microwindows https://github.com/ghaerr/microwindows.git 3b20527696f29ddd6726f291400895a034fbec0a
musl https://git.musl-libc.org/git/musl 7813e9119eb5fe681b6750b8a033a0490bca0941
runit https://github.com/g-pape/runit.git 0735b3f0ffb1bca58e9aadf5016b6172c47e9c69
skia https://github.com/google/skia.git c496445d4864fd836466ae5d4be51ee259f7684d
REFERENCES
