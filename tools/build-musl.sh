#!/bin/sh
set -eu

exec sh "$(dirname -- "$0")/../ddos/ports/musl/build.sh" "$@"
