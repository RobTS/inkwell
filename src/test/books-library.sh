#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT HUP INT TERM
${CC:-cc} -std=gnu11 -O1 -g -Wall -Wno-unused-function -Wno-unused-variable -fno-omit-frame-pointer \
    -fsanitize=address,undefined -I"$ROOT/third_party/stb" -I"$ROOT/third_party/puff" \
    "-DDOCS=\"$W/documents\"" "-DSTATE_DIR=\"$W/reader\"" \
    "$ROOT/src/test/books-library.c" "$ROOT/third_party/puff/puff.c" -lm -lutil -o "$W/test"
ASAN_OPTIONS=detect_leaks=1 "$W/test" "$W"
