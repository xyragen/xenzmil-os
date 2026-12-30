# Quick install guide

The live image has the tools needed to make a disk and install XenzmilOS from
source. `xenz-install` automates the whole flow. The manual steps below show
the same steps with the standard boot filesystem layout. The target root is
`/mnt/xenzmil/`.

## Automated install

Boot the ISO, log in as `root`, and run:

```sh
xenz-install --disk /dev/vda --boot uefi --yes
```

Replace `/dev/vda` with the target disk. Use `--boot bios` for a Legacy BIOS
system. Other options are `--root <path>`, `--esp-size <size>`, `--hostname
<name>`, and `--root-password <pw>`. Without `--yes`, the installer asks before
it erases the disk.

The installer partitions and formats the disk, mounts the new root at
`/mnt/xenzmil`, copies the offline recipe and index snapshot plus the seed
toolchain runtime into the new root, and installs the base package set from
source with `xenz pkg --install`. It copies the live account, PAM, console,
and OpenRC service configuration, writes `/etc/fstab` and `/etc/hostname`,
copies the kernel to `/boot/vmlinuz-linux`, runs `dracut` for
`/boot/initramfs-linux.img`, installs GRUB, writes `/boot/grub/grub.cfg`,
enables the OpenRC services, and sets the root password. The installed root
uses Bash as its interactive root shell. Package builds from source can take
a long time, especially the Linux kernel.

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

The live image stores the package recipe and index snapshot in
`/var/cache/xenz/pkgs`. `xenz sync` clones the upstream repositories into
`/var/db/xenz/index` and `/var/db/xenz/pkgs`. Install the base packages into
the mounted disk:

```sh
xenz pkg --install <category/package> --root=/mnt/xenzmil
```

The native binutils, glibc, and GCC recipes and the bootstrap recipes are
present. `--chroot` runs package build steps inside the target root with its
own compiler and libraries. An automatic command for the full native
bootstrap sequence is not ready yet. See `setup.md` and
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
