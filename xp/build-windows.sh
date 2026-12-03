#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
out=${1:?output directory required}
mkdir -p "$out"
i686-w64-mingw32-gcc -Os -Wall -Wextra -Werror -mconsole -Wl,--major-subsystem-version,5,--minor-subsystem-version,1 -o "$out/okb-xp-setup.exe" "$here/xp-setup.c" -ladvapi32 -luser32
file "$out/okb-xp-setup.exe"
i686-w64-mingw32-objdump -p "$out/okb-xp-setup.exe" | grep -E 'MajorSubsystemVersion|MinorSubsystemVersion|DLL Name'
