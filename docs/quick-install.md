# Manual install guide

XenzmilOS is installed by hand from the live image. There is no disk installer.
This guide installs the base package set and makes the disk bootable. The
target root is `/mnt/xenzmil/`. Use a disk with at least 8 GiB free. Package
builds run from source and can take a long time, especially the kernel.

## 1. Boot and connect

Boot the ISO, log in as `root` with no password, and start the network:

```sh
rc-service dhcpcd start
ip addr
```

## 2. Partition, format, and mount the target

Find the target disk and set its path in a shell variable:

```sh
lsblk
disk=/dev/vda
part1=/dev/vda1
part2=/dev/vda2
```

Replace `/dev/vda` with your disk, for example `/dev/sda`. For a disk name that
ends in a digit, such as `/dev/nvme0n1`, the partition names are
`/dev/nvme0n1p1` and `/dev/nvme0n1p2`.

For UEFI, make a GPT with an EFI system partition and one root partition:

```sh
sgdisk --clear "$disk"
sgdisk --new=1:0:+512M --typecode=1:ef00 --change-name=1:EFI "$disk"
sgdisk --new=2:0:0 --typecode=2:8300 --change-name=2:xenzmil-root "$disk"
partprobe "$disk"
```

For Legacy BIOS, make a 2 MiB BIOS boot partition instead of the EFI system
partition:

```sh
sgdisk --clear "$disk"
sgdisk --new=1:0:+2M --typecode=1:ef02 --change-name=1:BIOS-boot "$disk"
sgdisk --new=2:0:0 --typecode=2:8300 --change-name=2:xenzmil-root "$disk"
partprobe "$disk"
```

Format the root partition, mount it, and then create the mount points inside
it. Mount the root partition first, so the new directories stay on the target
disk:

```sh
mkfs.ext4 -F -L xenzmil-root "$part2"
mkdir -p /mnt/xenzmil
mount "$part2" /mnt/xenzmil
mkdir -p /mnt/xenzmil/boot/grub
```

For UEFI, format and mount the EFI system partition under `/boot/efi`:

```sh
mkfs.vfat -F 32 -n EFI "$part1"
mkdir -p /mnt/xenzmil/boot/efi
mount "$part1" /mnt/xenzmil/boot/efi
```

You can also use `cfdisk`, `fdisk`, or `parted` to make the partitions.

## 3. Seed the target root

Copy the seed compiler, package tools, and offline recipe snapshot from the
live image into the target root:

```sh
mkdir -p /mnt/xenzmil/var/cache/xenz/pkgs /mnt/xenzmil/var/db/xenz/provided \
  /mnt/xenzmil/usr/bin /mnt/xenzmil/usr/libexec/packagepatch \
  /mnt/xenzmil/usr/libexec/xenz
cp -a /var/cache/xenz/pkgs/. /mnt/xenzmil/var/cache/xenz/pkgs/
cp -a /usr/bin/packagepatch /mnt/xenzmil/usr/bin/
cp -a /usr/libexec/packagepatch/. /mnt/xenzmil/usr/libexec/packagepatch/
cp -a /usr/libexec/xenz/bootstrap /mnt/xenzmil/usr/libexec/xenz/bootstrap
```

Make the merged `/usr` layout:

```sh
mkdir -p /mnt/xenzmil/usr/bin /mnt/xenzmil/usr/sbin /mnt/xenzmil/usr/lib
ln -sfn usr/bin /mnt/xenzmil/bin
ln -sfn usr/sbin /mnt/xenzmil/sbin
ln -sfn usr/lib /mnt/xenzmil/lib
ln -sfn lib /mnt/xenzmil/lib64
ln -sfn lib /mnt/xenzmil/usr/lib64
```

Copy the runtime libraries and headers from the seed compiler sysroot:

```sh
bootstrap_sysroot=/mnt/xenzmil/usr/libexec/xenz/bootstrap/host/x86_64-buildroot-linux-gnu/sysroot
cp -a "$bootstrap_sysroot/lib/." /mnt/xenzmil/usr/lib/
mkdir -p /mnt/xenzmil/usr/include
cp -a "$bootstrap_sysroot/usr/include/." /mnt/xenzmil/usr/include/
for library in "$bootstrap_sysroot"/usr/lib/libstdc++.so.6*; do
  [ -e "$library" ] || continue
  cp -a "$library" /mnt/xenzmil/usr/lib/
done
install -Dm755 "$bootstrap_sysroot/usr/bin/ldd" /mnt/xenzmil/usr/bin/ldd
install -Dm755 "$bootstrap_sysroot/sbin/ldconfig" /mnt/xenzmil/usr/sbin/ldconfig
install -Dm644 /etc/nsswitch.conf /mnt/xenzmil/etc/nsswitch.conf
install -Dm644 /etc/ld.so.cache /mnt/xenzmil/etc/ld.so.cache
if [ -f /etc/ld.so.conf ]; then
  install -Dm644 /etc/ld.so.conf /mnt/xenzmil/etc/ld.so.conf
fi
```

Mark the build tools as provided by the live host while the packages are
installed. Without these markers, dependency cycles between the base tools
stop the install:

```sh
for package_id in dev-lang/perl dev-lang/python dev-vcs/git net-misc/curl \
  sys-apps/bash sys-apps/coreutils sys-apps/grep sys-apps/sed \
  sys-devel/autoconf sys-devel/automake sys-devel/bison sys-devel/flex \
  sys-devel/gettext sys-devel/libtool sys-devel/m4 sys-devel/make \
  sys-devel/meson sys-devel/ninja sys-devel/patch sys-devel/pkgconf \
  sys-devel/texinfo; do
  category=${package_id%%/*}
  name=${package_id#*/}
  mkdir -p "/mnt/xenzmil/var/db/xenz/provided/$category"
  printf 'provided by the live host during manual install\n' \
    > "/mnt/xenzmil/var/db/xenz/provided/$category/$name"
done
```

## 4. Install the base packages from source

`xenz` runs on the live image and installs into the mounted target. Each
package is built from source and recorded in an installed manifest. A package
that is already installed is skipped, so you can run the loop again after you
fix an error:

```sh
for package in \
  sys-libs/zlib sys-libs/xz sys-libs/zstd sys-libs/bzip2 sys-libs/ncurses \
  sys-libs/readline sys-libs/libffi sys-libs/libuuid sys-libs/libcap \
  sys-libs/gdbm sys-libs/sqlite sys-libs/attr sys-libs/acl sys-libs/libxcrypt \
  sys-libs/openssl sys-libs/pam sys-libs/libyaml sys-libs/popt \
  dev-libs/libnl sys-devel/make sys-devel/m4 sys-devel/autoconf \
  sys-devel/automake sys-devel/flex sys-devel/bison sys-devel/patch \
  sys-devel/texinfo sys-devel/libtool sys-devel/gettext sys-devel/meson \
  sys-devel/ninja sys-devel/pkgconf sys-kernel/linux-headers sys-kernel/linux \
  sys-kernel/wireless-regdb sys-apps/dash sys-apps/bash sys-apps/coreutils \
  sys-apps/gawk sys-apps/zstd sys-apps/file sys-apps/less sys-apps/kbd \
  sys-apps/kmod sys-apps/dracut sys-apps/procps sys-apps/gzip sys-apps/tar \
  sys-apps/grep sys-apps/sed sys-apps/diffutils sys-apps/findutils \
  sys-apps/which sys-apps/util-linux sys-apps/nano sys-apps/gptfdisk \
  sys-apps/parted sys-apps/shadow sys-apps/eudev net-misc/curl dev-vcs/git \
  sys-boot/grub sys-apps/e2fsprogs sys-apps/dosfstools sys-apps/iproute2 \
  sys-apps/dhcpcd sys-apps/iputils sys-apps/wpa_supplicant \
  sys-apps/ca-certificates sys-apps/openrc sys-apps/xenz dev-lang/lua \
  dev-lang/perl dev-lang/python; do
  xenz pkg --install "$package" --root=/mnt/xenzmil
done
```

## 5. Add the live system configuration

Copy the account, PAM, console, and OpenRC service files that the base recipes
do not install:

```sh
for file in passwd group shells securetty profile inittab hosts os-release; do
  install -Dm644 "/etc/$file" "/mnt/xenzmil/etc/$file"
done
printf '%s\n' 'XenzmilOS mainline 0.1 (rolling)' > /mnt/xenzmil/etc/issue
install -Dm600 /etc/shadow /mnt/xenzmil/etc/shadow
if [ -f /etc/gshadow ]; then
  install -Dm600 /etc/gshadow /mnt/xenzmil/etc/gshadow
fi
cp -a /etc/profile.d /etc/pam.d /etc/conf.d /mnt/xenzmil/etc/
install -Dm755 /etc/init.d/udev /mnt/xenzmil/etc/init.d/udev
install -Dm755 /etc/init.d/dhcpcd /mnt/xenzmil/etc/init.d/dhcpcd
ln -sfn dash /mnt/xenzmil/usr/bin/sh
ln -sfn agetty /mnt/xenzmil/usr/sbin/getty
for tool in ar as ld nm objcopy objdump ranlib readelf strip; do
  ln -sfn "/usr/libexec/xenz/bootstrap/host/bin/x86_64-buildroot-linux-gnu-$tool" \
    "/mnt/xenzmil/usr/bin/$tool"
done
for compiler in gcc cc; do
  ln -sfn /usr/libexec/xenz/bootstrap/host/bin/x86_64-buildroot-linux-gnu-gcc.br_real \
    "/mnt/xenzmil/usr/bin/$compiler"
done
for compiler in g++ c++; do
  ln -sfn /usr/libexec/xenz/bootstrap/host/bin/x86_64-buildroot-linux-gnu-g++.br_real \
    "/mnt/xenzmil/usr/bin/$compiler"
done
for tool in gperf help2man rsync getconf; do
  if [ -x "/usr/bin/$tool" ]; then
    install -Dm755 "/usr/bin/$tool" "/mnt/xenzmil/usr/bin/$tool"
  fi
done
install -Dm755 /usr/bin/busybox /mnt/xenzmil/usr/bin/busybox
ln -sfn busybox /mnt/xenzmil/usr/bin/cpio
mkdir -p /mnt/xenzmil/dev /mnt/xenzmil/proc /mnt/xenzmil/sys \
  /mnt/xenzmil/run /mnt/xenzmil/tmp /mnt/xenzmil/root /mnt/xenzmil/home \
  /mnt/xenzmil/mnt /mnt/xenzmil/opt /mnt/xenzmil/srv \
  /mnt/xenzmil/usr/local/bin /mnt/xenzmil/var/tmp
chmod 1777 /mnt/xenzmil/tmp /mnt/xenzmil/var/tmp
chmod 700 /mnt/xenzmil/root
ln -sfn ../proc/self/mounts /mnt/xenzmil/etc/mtab
```

Write the target configuration. The target uses the seed compiler until you
install the native binutils, glibc, and GCC recipes with `--chroot`. Then
change `CC`, `CXX`, and `LD` to `gcc`, `g++`, and `ld`:

```sh
mkdir -p /mnt/xenzmil/etc/xenz/build
cat > /mnt/xenzmil/etc/xenz/xenz.conf <<'EOF'
[system]
hostname = "xenzmil"
init = "openrc"
init_sh = "/bin/dash"
user_sh = "/bin/bash"
initramfs = "dracut"

[repos]
index = "https://github.com/xyragen/xenzmil-index.git"
pkgs = "https://github.com/xyragen/xenz-pkg-repo.git"
local_iso_pkgs = "/var/cache/xenz/pkgs"
local_overlay = "/var/db/xenz/pkgs"

[kernel]
source = "https://git.kernel.org/pub/scm/linux/kernel/git/stable/linux.git"
version = "6.18"
config = "/etc/xenz/kernel.config"
localmodconfig = false
strip_debug = false
EOF
cat > /mnt/xenzmil/etc/xenz/build/make.conf <<'EOF'
CC="/usr/libexec/xenz/bootstrap/host/bin/x86_64-buildroot-linux-gnu-gcc.br_real"
CXX="/usr/libexec/xenz/bootstrap/host/bin/x86_64-buildroot-linux-gnu-g++.br_real"
LD="/usr/libexec/xenz/bootstrap/host/bin/x86_64-buildroot-linux-gnu-ld"
CFLAGS="-march=x86-64 -mtune=generic -I/usr/include"
CXXFLAGS="-march=x86-64 -mtune=generic -I/usr/include"
LDFLAGS="-L/usr/lib -Wl,-rpath-link,/usr/lib"
LTO=false
MAKEOPTS="-j4"
USE="-systemd"
EOF
```

Change `MAKEOPTS` to match the target CPU count. The installed system also
carries the offline recipe snapshot in `/var/cache/xenz/pkgs`. Run `xenz sync`
on the installed system to clone the upstream repositories into
`/var/db/xenz` and get updates.

## 6. Write the boot files and enable services

Find the installed kernel release and copy the kernel image to
`/boot/vmlinuz-linux`:

```sh
kernel_release=
for release_dir in /mnt/xenzmil/usr/lib/modules/*; do
  if [ -f "$release_dir/vmlinuz" ]; then
    kernel_release=$(basename -- "$release_dir")
    break
  fi
done
echo "$kernel_release"
install -Dm644 "/mnt/xenzmil/usr/lib/modules/$kernel_release/vmlinuz" \
  /mnt/xenzmil/boot/vmlinuz-linux
printf '%s\n' xenzmil > /mnt/xenzmil/etc/hostname
```

Write the filesystem table. For UEFI include the EFI partition:

```sh
root_uuid=$(blkid -s UUID -o value "$part2")
esp_uuid=$(blkid -s UUID -o value "$part1")
cat > /mnt/xenzmil/etc/fstab <<EOF
/dev/disk/by-uuid/$root_uuid  /          ext4  defaults  0 1
/dev/disk/by-uuid/$esp_uuid   /boot/efi  vfat  defaults  0 2
EOF
```

For Legacy BIOS, write the root line only:

```sh
root_uuid=$(blkid -s UUID -o value "$part2")
cat > /mnt/xenzmil/etc/fstab <<EOF
/dev/disk/by-uuid/$root_uuid  /  ext4  defaults  0 1
EOF
```

Bind mount the kernel filesystems for the chroot, then build the initramfs:

```sh
for mount_point in dev proc sys; do
  mkdir -p "/mnt/xenzmil/$mount_point"
  mount --bind "/$mount_point" "/mnt/xenzmil/$mount_point"
done
chroot /mnt/xenzmil /bin/sh -c "dracut --force --kver '$kernel_release' /boot/initramfs-linux.img"
```

Write the GRUB configuration:

```sh
cat > /mnt/xenzmil/boot/grub/grub.cfg <<EOF
set default=0
set timeout=3
search --no-floppy --fs-uuid --set=root $root_uuid
menuentry "XenzmilOS" {
    linux /boot/vmlinuz-linux root=UUID=$root_uuid rw
    initrd /boot/initramfs-linux.img
}
EOF
```

Install GRUB for UEFI:

```sh
chroot /mnt/xenzmil grub-install --target=x86_64-efi \
  --efi-directory=/boot/efi --bootloader-id=XenzmilOS --no-nvram
mkdir -p /mnt/xenzmil/boot/efi/EFI/BOOT
cp /mnt/xenzmil/boot/efi/EFI/XenzmilOS/grubx64.efi \
  /mnt/xenzmil/boot/efi/EFI/BOOT/BOOTX64.EFI
cp /mnt/xenzmil/boot/grub/grub.cfg /mnt/xenzmil/boot/efi/EFI/BOOT/grub.cfg
```

For Legacy BIOS, install GRUB to the disk:

```sh
chroot /mnt/xenzmil grub-install --target=i386-pc \
  --boot-directory=/boot "$disk"
```

Enter the target root to enable the network and device services and set the
root password:

```sh
chroot /mnt/xenzmil /bin/bash
```

In the chroot run:

```sh
rc-update add udev sysinit
rc-update add dhcpcd default
passwd root
exit
```

The `agetty.tty1` and `agetty.ttyS0` login services are already in the
`default` runlevel.

## 7. Reboot

Unmount the target, remove the ISO, and boot from the disk:

```sh
umount /mnt/xenzmil/dev /mnt/xenzmil/proc /mnt/xenzmil/sys
umount /mnt/xenzmil/boot/efi 2>/dev/null || true
umount /mnt/xenzmil
reboot
```

For Legacy BIOS, skip the `/boot/efi` unmount.
