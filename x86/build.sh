#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
i686-w64-mingw32-g++ -std=c++17 -O2 -Wall -Wextra -Wno-cast-function-type -municode -static -Wl,--no-insert-timestamp,--major-subsystem-version=6,--minor-subsystem-version=1 offline.cpp -o okb-offline.exe -lbcrypt -lole32 -ladvapi32 -lgdi32 -luser32
i686-w64-mingw32-g++ -std=c++17 -O2 -Wall -Wextra -municode -static -Wl,--no-insert-timestamp,--major-subsystem-version=6,--minor-subsystem-version=1 windows.cpp -o okb-windows.exe -lbcrypt -ladvapi32
i686-w64-mingw32-gcc -O2 -Wall -Wextra -Werror -municode -static -Wl,--no-insert-timestamp,--major-subsystem-version=6,--minor-subsystem-version=1 okb-winre-launcher.c -o okb-winre-launcher.exe
i686-w64-mingw32-objdump -p okb-offline.exe | sed -n "/DLL Name:/p"
i686-w64-mingw32-objdump -p okb-winre-launcher.exe | sed -n "/DLL Name:/p"
sha256sum okb-offline.exe okb-windows.exe okb-winre-launcher.exe
