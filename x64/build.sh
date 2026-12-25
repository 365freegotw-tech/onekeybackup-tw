#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
x86_64-w64-mingw32-g++ -std=c++17 -O2 -Wall -Wextra -Wno-cast-function-type -municode -static -Wl,--no-insert-timestamp offline.cpp -o okb-offline.exe -lbcrypt -lole32 -ladvapi32 -lgdi32 -luser32
x86_64-w64-mingw32-objdump -p okb-offline.exe | sed -n '/DLL Name:/p'
sha256sum okb-offline.exe
