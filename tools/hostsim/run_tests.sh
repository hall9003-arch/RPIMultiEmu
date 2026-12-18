#!/bin/sh
set -e
cd "$(dirname "$0")"
make clean >/dev/null
make -j"$(nproc 2>/dev/null || echo 2)" test
