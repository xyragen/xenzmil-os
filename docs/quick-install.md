# Quick install guide

The live image has the tools needed to make a disk and install XenzmilOS from
source. The automated installer is not ready yet. These steps show the manual
flow with the standard boot filesystem layout. The target root is
`/mnt/xenzmil/`.

## 1. Boot and connect

Boot the ISO, log in as `root` with no password, and bring up the network:

```sh
rc-service dhcpcd start
ip addr
```

## 2. Make the disk and mount the target

Find the target disk:

```sh
lsblk
```

Make a GPT partition table, an EFI system partition, and one root partition:

```sh
sgdisk --clear /dev/vda
sgdisk --new=1:0:+512M --typecode=1:ef00 --change-name=1:EFI /dev/vda
sgdisk --new=2:0:0 --typecode=2:8300 --change-name=2:root /dev/vda
partprobe /dev/vda
```

You can also use `cfdisk`, `fdisk`, or `parted` instead.

Format the partitions and mount the standard layout:

```sh
mkfs.vfat -F 32 /dev/vda1
mkfs.ext4 /dev/vda2
mkdir -p /mnt/xenzmil/boot/efi
mount /dev/vda2 /mnt/xenzmil
mount /dev/vda1 /mnt/xenzmil/boot/efi
```

The installed system uses `/boot` for the kernel, initramfs, and GRUB config,
and `/boot/efi` for the EFI system partition:

```sh
mkdir -p /mnt/xenzmil/boot/grub
```

## 3. Install packages

The live image stores the package recipes and index in
`/var/cache/xenz/pkgs` and `/var/db/xenz`. Install the base packages into the
mounted disk:

```sh
xenz pkg --install <category/package> --root=/mnt/xenzmil
```

The native binutils, glibc, and GCC recipes are present, but the bootstrap
stage runner for building them from the seed compiler is not ready yet. The
package list also still needs the complete base-system set. See `setup.md` and
`bootstrap-packages.md` in this folder for the current limits.

## 4. Write the filesystem table and boot files

After the base packages are installed, write the standard mount table:

```sh
cat > /mnt/xenzmil/etc/fstab <<'EOF'
/dev/vda2  /          ext4  defaults  0 1
/dev/vda1  /boot/efi  vfat  defaults  0 2
EOF
```

Keep the kernel at `/boot/vmlinuz-linux` and the initramfs at
`/boot/initramfs-linux.img`. `/boot/grub/grub.cfg` should point to those paths:

```
linux /boot/vmlinuz-linux root=/dev/vda2 rw
initrd /boot/initramfs-linux.img
```

## 5. Enable OpenRC services and install the bootloader

From a chroot in `/mnt/xenzmil`, enable the standard OpenRC services:

```sh
chroot /mnt/xenzmil /bin/bash
rc-update add udev sysinit
rc-update add dhcpcd default
rc-update add agetty.tty1 default
rc-update add agetty.ttyS0 default
```

Install GRUB for UEFI or BIOS from the chroot. For UEFI:

```sh
grub-install --target=x86_64-efi --efi-directory=/boot/efi --bootloader-id=XenzmilOS
grub-mkconfig -o /boot/grub/grub.cfg
```

For Legacy BIOS:

```sh
grub-install --target=i386-pc /dev/vda
grub-mkconfig -o /boot/grub/grub.cfg
```

Keep the live ISO mounted so you can copy files from it when needed. Exit the
chroot with `exit`.

## 6. Reboot

Unmount the disk, remove the ISO, and boot from the disk:

```sh
umount /mnt/xenzmil/boot/efi /mnt/xenzmil
reboot
```
