#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
i686-w64-mingw32-gcc -Os -Wall -Wextra -Werror -municode -mwindows \
 -Wl,--major-subsystem-version,5,--minor-subsystem-version,1 \
 -o "$here/../OneKeyBackup.exe" "$here/launcher.c" -luser32 -lgdi32
