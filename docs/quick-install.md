# Quick install guide

The live image has the tools needed to make a disk and install XenzmilOS from
source. The automated installer is not ready yet. These steps show the manual
flow.

## 1. Boot and connect

Boot the ISO, log in as `root` with no password, and bring up the network:

```sh
rc-service network start
ip addr show eth0
```

## 2. Make the disk

Find the target disk:

```sh
lsblk
```

Make a GPT partition table and one root partition with the EFI system
partition tool:

```sh
sgdisk --clear /dev/vda
sgdisk --new=1:0:+512M --typecode=1:ef00 --change-name=1:EFI /dev/vda
sgdisk --new=2:0:0 --typecode=2:8300 --change-name=2:root /dev/vda
partprobe /dev/vda
```

You can also use `cfdisk`, `fdisk`, or `parted` instead.

Format the partitions:

```sh
mkfs.vfat -F 32 /dev/vda1
mkfs.ext4 /dev/vda2
mount /dev/vda2 /mnt
mkdir -p /mnt/boot/efi
mount /dev/vda1 /mnt/boot/efi
```

## 3. Install packages

The live image stores the package recipes and index in
`/var/cache/xenz/pkgs` and `/var/db/xenz`. Install the base packages into the
mounted disk:

```sh
xenz pkg --install <category/package> --root=/mnt
```

The package list and package recipes still need the first complete native
toolchain and base-system set. See `setup.md` and `bootstrap-packages.md` in
this folder for the current limits.

## 4. Install the bootloader

After the target system has the kernel and GRUB packages, install GRUB for
UEFI or BIOS from a chroot in the mounted disk. Keep the live ISO mounted so
you can copy files from it when needed.

## 5. Reboot

Unmount the disk, remove the ISO, and boot from the disk:

```sh
umount /mnt/boot/efi /mnt
reboot
```
