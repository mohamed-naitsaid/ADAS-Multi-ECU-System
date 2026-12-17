#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
if [ "$(getconf LONG_BIT)" != 64 ]; then echo 'CVC Simulink: Linux 64 bits requis'; exit 2; fi
cmake -S . -B build-rpi -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build build-rpi --parallel 2
