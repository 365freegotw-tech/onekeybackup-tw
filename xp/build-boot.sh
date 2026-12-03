#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
out=${1:?output directory required}
mkdir -p "$out/boot" "$out/grub4dos"
url=https://github.com/chenall/grub4dos/releases/download/2020-08-09-0da21fe/grub4dos-0.4.6a-2020-08-09.7z
archive="$out/grub4dos/grub4dos.7z"
[ -f "$archive" ] || curl -L --fail --silent --show-error -o "$archive" "$url"
printf '%s  %s\n' 73fd88d7eb231bf0321f6159e0f40e7d4dd18529d8b6f6dde2a0f1b2555c571f "$archive" | sha256sum -c -
7z e -so "$archive" grub4dos-0.4.6a/grldr > "$out/boot/grldr"
printf '%s  %s\n' dece3f8d20f84ae0d0fb892b5c3a2d19e7233d0d8885b0027a6f43d77239128d "$out/boot/grldr" | sha256sum -c -
cp "$here/menu.lst" "$out/boot/menu.lst"
cp "$out/vmlinuz-i686" "$out/boot/vmlinuz-i686"
cp "$out/initramfs-i686.gz" "$out/boot/initramfs-i686.gz"
sha256sum "$out/boot/"*
