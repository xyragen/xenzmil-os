#!/bin/sh
# Copyright (C) 2026 Xyragen
# Proprietary Software
# All Rights Reserved.
#
# Use of this software is permitted only as authorized
# under an applicable license agreement.
#
# Unauthorized copying, modification, or redistribution
# of the source code is prohibited.

set -eu

binaries_dir=${1:?Buildroot binaries directory is required}
script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
repo_root=$(CDPATH= cd -- "$script_dir/../.." && pwd -P)
buildroot_output=$(CDPATH= cd -- "$binaries_dir/.." && pwd -P)
host_dir=$buildroot_output/host
iso_dir=$binaries_dir/live-iso
initramfs_dir=$binaries_dir/live-initramfs
iso_path=$binaries_dir/xenzmil-os.iso

for required_path in "$binaries_dir/bzImage" "$binaries_dir/grub-eltorito.img" \
	"$binaries_dir/efi-part/EFI/BOOT/bootx64.efi" \
	"$binaries_dir/rootfs.squashfs" \
	"$host_dir/bin/xorriso" "$host_dir/sbin/mkfs.vfat" \
	"$host_dir/bin/mcopy" "$host_dir/bin/fakeroot" \
	"$host_dir/bin/x86_64-buildroot-linux-gnu-gcc" \
	"$script_dir/live-init.c"; do
	if [ ! -e "$required_path" ]; then
		echo "xenzmil post-image: required path not found: $required_path" >&2
		exit 1
	fi
done

for regulatory_file in regulatory.db regulatory.db.p7s; do
	if [ ! -e "$buildroot_output/target/usr/lib/firmware/$regulatory_file" ]; then
		echo "xenzmil post-image: missing firmware file: $regulatory_file" >&2
		exit 1
	fi
done

rm -rf "$iso_dir" "$initramfs_dir"
mkdir -p "$iso_dir/boot/grub" \
	"$iso_dir/EFI/BOOT" "$iso_dir/x86_64" "$iso_dir/docs/xenz-util" \
	"$initramfs_dir/dev" "$initramfs_dir/proc" "$initramfs_dir/sys" \
	"$initramfs_dir/cdrom" "$initramfs_dir/lower" \
	"$initramfs_dir/overlay" "$initramfs_dir/newroot" \
	"$initramfs_dir/lib/firmware"
cp "$buildroot_output/target/usr/lib/firmware/regulatory.db" \
	"$buildroot_output/target/usr/lib/firmware/regulatory.db.p7s" \
	"$initramfs_dir/lib/firmware/"

"$host_dir/bin/x86_64-buildroot-linux-gnu-gcc" -static -Os -s \
	-march=x86-64 -mtune=generic -Wall -Wextra \
	-o "$initramfs_dir/init" "$script_dir/live-init.c"
XENZ_INITRAMFS_DIR=$initramfs_dir \
	XENZ_INITRAMFS_CPIO=$iso_dir/boot/initramfs-linux.img.raw \
	"$host_dir/bin/fakeroot" -- sh -c '
		cd "$XENZ_INITRAMFS_DIR" || exit 1
		mknod -m 0622 dev/console c 5 1
		mknod -m 0666 dev/null c 1 3
		find . -print | LC_ALL=C sort | cpio --quiet -o -H newc > "$XENZ_INITRAMFS_CPIO"
	'
gzip -9 -n -c "$iso_dir/boot/initramfs-linux.img.raw" \
	> "$iso_dir/boot/initramfs-linux.img"
rm -f "$iso_dir/boot/initramfs-linux.img.raw"

cp "$binaries_dir/bzImage" "$iso_dir/boot/vmlinuz-linux"
cp "$binaries_dir/grub-eltorito.img" "$iso_dir/boot/grub/grub-eltorito.img"
cp "$script_dir/grub.cfg" "$iso_dir/boot/grub/grub.cfg"
cp "$binaries_dir/rootfs.squashfs" "$iso_dir/x86_64/airootfs.sfs"
cp "$binaries_dir/efi-part/EFI/BOOT/bootx64.efi" \
	"$iso_dir/EFI/BOOT/BOOTx64.EFI"
cp "$binaries_dir/efi-part/EFI/BOOT/grub.cfg" \
	"$iso_dir/EFI/BOOT/grub.cfg"
for doc in "$repo_root/README.md" "$repo_root/docs/quick-install.md" \
	"$repo_root/docs/setup.md" "$repo_root/docs/iso.md"; do
	cp "$doc" "$iso_dir/docs/"
done
for doc in "$repo_root/../xenz-util/README.md" \
	"$repo_root/../xenz-util"/docs/*.md; do
	cp "$doc" "$iso_dir/docs/xenz-util/"
done

dd if=/dev/zero of="$iso_dir/boot/fat.efi" bs=1M count=2 status=none
"$host_dir/sbin/mkfs.vfat" "$iso_dir/boot/fat.efi" >/dev/null
"$host_dir/bin/mcopy" -p -m -i "$iso_dir/boot/fat.efi" -s \
	"$binaries_dir/efi-part/EFI" ::/

"$host_dir/bin/xorriso" -as mkisofs \
	-J -R -V "XENZMILOS" \
	-b boot/grub/grub-eltorito.img \
	-no-emul-boot -boot-load-size 4 -boot-info-table \
	-eltorito-alt-boot --efi-boot boot/fat.efi -no-emul-boot \
	-o "$iso_path" "$iso_dir"

rm -rf "$iso_dir" "$initramfs_dir"
echo "Created $iso_path"
