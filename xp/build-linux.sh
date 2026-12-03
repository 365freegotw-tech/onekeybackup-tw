#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
out=${1:?output directory required}
mkdir -p "$out"
root="$out/rootfs"
base=https://dl-cdn.alpinelinux.org/alpine/v3.22
archive=alpine-minirootfs-3.22.8-x86.tar.gz
curl -fsSLo "$out/$archive" "$base/releases/x86/$archive"
curl -fsSLo "$out/$archive.sha256" "$base/releases/x86/$archive.sha256"
(cd "$out" && sha256sum -c "$archive.sha256")
sudo rm -rf "$root"
mkdir -p "$root"
sudo tar -xzf "$out/$archive" -C "$root"
printf "%s\n" "$base/main" "$base/community" | sudo tee "$root/etc/apk/repositories" >/dev/null
sudo cp /etc/resolv.conf "$root/etc/resolv.conf"
sudo chroot "$root" /sbin/apk add --no-cache linux-virt wimlib ntfs-3g util-linux coreutils
sudo install -m 755 "$here/init" "$root/init"
sudo install -m 755 "$here/okb-menu" "$root/usr/local/bin/okb-menu"
sudo mkdir -p "$root/dev" "$root/proc" "$root/sys"
[ -e "$root/dev/console" ] || sudo mknod -m 600 "$root/dev/console" c 5 1
[ -e "$root/dev/null" ] || sudo mknod -m 666 "$root/dev/null" c 1 3
sudo cp "$root/boot/vmlinuz-virt" "$out/vmlinuz-i686"
# Record installed package metadata before stripping build-host remnants
sudo cp "$root/lib/apk/db/installed" "$out/apk-installed.db"
# Strip build-host network config, caches, histories, and unused /boot copies before packing cpio
sudo rm -f "$root/etc/resolv.conf"
printf "127.0.0.1\tlocalhost localhost.localdomain\n::1\t\tlocalhost localhost.localdomain\n" | sudo tee "$root/etc/hosts" >/dev/null
printf "localhost\n" | sudo tee "$root/etc/hostname" >/dev/null
sudo rm -rf "$root/var/cache/apk/"* "$root/tmp/"* "$root/tmp/".[!.]* "$root/root/".*history "$root/boot"
# Remove sample private-IP comment lines from unused PAM/OpenSSL example configs
for cfg in "$root/etc/security/access.conf" "$root/etc/ssl/openssl.cnf" "$root/etc/ssl/openssl.cnf.dist"; do
    if [ -f "$cfg" ]; then
        sudo sed -i "/192\.168\./d" "$cfg"
    fi
done
(cd "$root" && sudo find . -print | LC_ALL=C sort | sudo cpio -o -H newc --quiet | gzip -1 > "$out/initramfs-i686.gz")
file "$out/vmlinuz-i686" "$out/initramfs-i686.gz"
sha256sum "$out/vmlinuz-i686" "$out/initramfs-i686.gz"
