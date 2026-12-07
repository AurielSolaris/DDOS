#!/bin/sh
set -eu

exec sh "$(dirname -- "$0")/../ddos/ports/runit/build.sh" "$@"
