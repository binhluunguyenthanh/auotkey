#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
q=access/managed_components/espressif__quickjs-ng/quickjs-ng
mkdir -p host/build
cc -O2 -D_GNU_SOURCE -I"$q" host/vm_smoke.c "$q/quickjs.c" "$q/dtoa.c" "$q/libregexp.c" "$q/libunicode.c" -lm -pthread -o host/build/vm-smoke
host/build/vm-smoke access/main/engine.js
