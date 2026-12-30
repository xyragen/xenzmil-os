# Manual install guide

XenzmilOS is installed by hand from the live image. There is no disk installer.
You partition the disk, mount the target, configure `/etc/xenz/xenz.conf` and
`/etc/xenz/build/make.conf`, build and install the packages from source, and
write the boot files. The target root is `/mnt/xenzmil/`.

## 1. Boot and connect

Boot the ISO, log in as `root` with no password, and start the network:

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

For Legacy BIOS, make a small BIOS boot partition with type `ef02` instead of
the EFI system partition. You can also use `cfdisk`, `fdisk`, or `parted`.

Format the partitions and mount the standard layout:

```sh
mkfs.vfat -F 32 /dev/vda1
mkfs.ext4 /dev/vda2
mkdir -p /mnt/xenzmil/boot/efi
mount /dev/vda2 /mnt/xenzmil
mount /dev/vda1 /mnt/xenzmil/boot/efi
mkdir -p /mnt/xenzmil/boot/grub
```

## 3. Create the target configuration

Xenz reads two files:

- `/etc/xenz/xenz.conf` for system, repository, kernel, and package settings.
- `/etc/xenz/build/make.conf` for compiler paths, flags, jobs, and `USE` flags.

Create them under the target root:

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
CC="gcc"
CXX="g++"
LD="ld"
CFLAGS="-O2 -pipe -march=x86-64"
CXXFLAGS="-O2 -pipe -march=x86-64"
LDFLAGS=""
LTO=false
MAKEOPTS="-j4"
USE="-systemd"
EOF
```

Change `MAKEOPTS` to match the target CPU count. The installed target uses its
own `gcc`, `g++`, and `ld` after the native toolchain is installed. If the
files are missing, `xenz` creates `/etc/xenz/xenz.conf` and
`/etc/xenz/build/make.conf` with defaults on first use.

Copy the base account, shell, PAM, console, and OpenRC service files from the
live image, then edit the target host name:

```sh
mkdir -p /mnt/xenzmil/etc
cp -a /etc/passwd /etc/group /etc/shadow /etc/gshadow /etc/shells \
  /etc/securetty /etc/issue /etc/profile /etc/inittab /etc/hosts \
  /etc/os-release /mnt/xenzmil/etc/
cp -a /etc/profile.d /etc/pam.d /etc/conf.d /etc/xenz /mnt/xenzmil/etc/
```

Make sure `/etc/shells` contains `/bin/bash`, and set the root shell to Bash
in `/mnt/xenzmil/etc/passwd`:

```sh
grep -q '^/bin/bash$' /mnt/xenzmil/etc/shells || echo /bin/bash >> /mnt/xenzmil/etc/shells
sed -i 's#^root:x:0:0:root:/root:/bin/sh$#root:x:0:0:root:/root:/bin/bash#' \
  /mnt/xenzmil/etc/passwd
```

The live ISO configuration and `make.conf` use the seed compiler under
`/usr/libexec/xenz/bootstrap/host/bin`. To build packages into the target from
the live image, either keep that path in the live file or copy the seed
compiler runtime into the target. After the native toolchain is installed,
switch the target `make.conf` to the native `gcc`, `g++`, and `ld` paths shown
above.

## 4. Install the base packages from source

The live image stores the recipe and index snapshot in `/var/cache/xenz/pkgs`.
`xenz sync` clones the upstream repositories into `/var/db/xenz/index` and
`/var/db/xenz/pkgs`. Install packages into the mounted target root:

```sh
xenz pkg --install <category/package> --root=/mnt/xenzmil
```

Install the base set from source:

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

The native binutils, glibc, and GCC recipes and the bootstrap recipes are
present. `--chroot` runs package build steps inside the target root with its
own compiler and libraries. See `setup.md` and `bootstrap-packages.md` in this
folder for the native bootstrap order and current limits.

## 5. Write the filesystem table and boot files

Write the standard mount table:

```sh
root_uuid=$(blkid -s UUID -o value /dev/vda2)
esp_uuid=$(blkid -s UUID -o value /dev/vda1)
cat > /mnt/xenzmil/etc/fstab <<EOF
/dev/disk/by-uuid/$root_uuid  /          ext4  defaults  0 1
/dev/disk/by-uuid/$esp_uuid   /boot/efi  vfat  defaults  0 2
EOF
```

For Legacy BIOS, omit the `/boot/efi` line.

Find the kernel release and copy the kernel image to `/boot/vmlinuz-linux`.
Build the initramfs with Dracut:

```sh
kernel_release=$(basename "$(dirname "$(find /mnt/xenzmil/usr/lib/modules -name vmlinuz | head -n 1)")")
mkdir -p /mnt/xenzmil/boot
cp "/mnt/xenzmil/usr/lib/modules/$kernel_release/vmlinuz" /mnt/xenzmil/boot/vmlinuz-linux
for mount_point in dev proc sys; do
  mount --bind "/$mount_point" "/mnt/xenzmil/$mount_point"
done
chroot /mnt/xenzmil dracut --force --kver "$kernel_release" /boot/initramfs-linux.img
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

## 6. Enable services and install the bootloader

Enter the target root:

```sh
chroot /mnt/xenzmil /bin/bash
```

Enable the standard OpenRC services and set the root password:

```sh
rc-update add udev sysinit
rc-update add dhcpcd default
rc-update add agetty.tty1 default
rc-update add agetty.ttyS0 default
passwd root
```

Install GRUB for UEFI:

```sh
grub-install --target=x86_64-efi --efi-directory=/boot/efi --bootloader-id=XenzmilOS --no-nvram
mkdir -p /boot/efi/EFI/BOOT
cp /boot/efi/EFI/XenzmilOS/grubx64.efi /boot/efi/EFI/BOOT/BOOTX64.EFI
cp /boot/grub/grub.cfg /boot/efi/EFI/BOOT/grub.cfg
```

For Legacy BIOS:

```sh
grub-install --target=i386-pc --boot-directory=/boot /dev/vda
```

Exit the chroot with `exit`.

## 7. Reboot

Unmount the target, remove the ISO, and boot from the disk:

```sh
umount /mnt/xenzmil/dev /mnt/xenzmil/proc /mnt/xenzmil/sys
umount /mnt/xenzmil/boot/efi /mnt/xenzmil
reboot
```
