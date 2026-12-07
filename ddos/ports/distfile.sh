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
