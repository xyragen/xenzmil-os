# XenzmilOS installation guide

XenzmilOS has no automatic installer. This guide installs the operating system
on a disk by hand from the live image. It follows a handbook layout: prepare
the disk, install a base system from source, configure it, and install the
bootloader.

Read a section before you run its commands. Replace example disk names with the
names of your own disks. The mount point for the new system is
`/mnt/xenzmil/`.

Before you begin, make sure you have:

- An x86-64 machine or virtual machine that boots via UEFI or Legacy BIOS.
- The XenzmilOS live image on a USB stick or virtual optical drive.
- A virtual disk of at least 40 GiB. The kernel and base packages are compiled
  from source; 8 GiB is not a practical installation target.
- For VirtualBox, use 8 GiB RAM, 2 or 4 virtual CPUs, a 40 GiB dynamically
  allocated SATA disk, and a NAT network adapter. More RAM and disk space help.
- Attach the XenzmilOS ISO to the virtual optical drive. VirtualBox defaults to
  Legacy BIOS; leave **Enable EFI** disabled unless you intentionally want to
  follow the UEFI partition and bootloader instructions.
- Network access. Package sources are fetched from upstream Git repositories,
  and building the base system from source takes time.

The `xenz` package manager is used during the install. Its full manual is in the
separate `xenz-util` repository (`README.md`, `docs/usage.md`, `docs/cli.md`,
`docs/configuration.md`). This guide shows only the commands needed to install
the operating system.

On the live system, the OS docs are in `/usr/share/doc/xenzmil/` and the
package manager docs are in `/usr/share/doc/xenz-util/`. The ISO stores the same
files under `/docs/` and `/docs/xenz-util/`.

Keep the same root shell open for the whole installation. Later steps reuse the
variables `$disk`, `$part1`, `$part2`, `$root_uuid`, and `$kernel_release`
that you set in earlier steps.

## Contents

1. [Boot the live image](#1-boot-the-live-image)
2. [Partition the disk](#2-partition-the-disk)
3. [Create filesystems and mount the target](#3-create-filesystems-and-mount-the-target)
4. [Prepare the target root](#4-prepare-the-target-root)
5. [Install the base system](#5-install-the-base-system)
6. [Configure the base system](#6-configure-the-base-system)
7. [Configure the kernel and bootloader](#7-configure-the-kernel-and-bootloader)
8. [Finish and reboot](#8-finish-and-reboot)
9. [After the first boot](#9-after-the-first-boot)

## 1. Boot the live image

### VirtualBox settings

For a straightforward test VM, create a Linux 64-bit virtual machine with
8 GiB of RAM, 2 virtual CPUs, a 40 GiB dynamically allocated SATA disk, and
one NAT network adapter. Attach the XenzmilOS ISO to the optical drive. Leave
**System → Motherboard → Enable EFI** unchecked for the default Legacy BIOS
path. If you enable EFI, keep it enabled for every boot and use the UEFI
partition and GRUB instructions instead. Do not switch firmware modes after
partitioning the virtual disk.

Boot the live image on the target machine. The GRUB menu has one entry,
`XenzmilOS live`. It boots on both BIOS and x86-64 UEFI systems, and starts a
login prompt on the video console (`tty1`) and on the serial console (`ttyS0`,
115200 baud).

The live system starts OpenRC and enables `udev` and `dhcpcd`. Log in as
`root` with no password:

```text
log in: root
password: (press Enter)
```

Check that the network is up:

```sh
ip addr
ip route
```

If `dhcpcd` did not start automatically, start it:

```sh
rc-service dhcpcd start
ip addr
```

The live root is a RAM overlay, so changes to the live system are lost on
reboot. The target disk is mounted and modified directly by the install
commands below. Start a strict shell so a failed command stops the procedure
instead of allowing later steps to run against an incomplete installation:

```sh
set -e
```

## 2. Partition the disk

Find the disk where XenzmilOS will be installed:

```sh
lsblk -o NAME,SIZE,TYPE,FSTYPE,MOUNTPOINT
```

In VirtualBox with a SATA virtual disk, the disk is normally `/dev/sda`.
A VirtIO disk is usually `/dev/vda`. Confirm the name in `lsblk`; do not assume
it. For the common VirtualBox SATA setup, set:

```sh
disk=/dev/sda
part1=/dev/sda1
part2=/dev/sda2
```

For `/dev/vda`, use `/dev/vda1` and `/dev/vda2`. If the disk name ends in a
digit, such as `/dev/nvme0n1` or `/dev/mmcblk0`, partition names add a `p`,
for example `/dev/nvme0n1p1` and `/dev/nvme0n1p2`.

Choose the partition layout that matches the firmware of the target machine:
UEFI or Legacy BIOS. Do not mix the two layouts.

| Firmware | Partition 1 | Partition 2 |
| --- | --- | --- |
| UEFI | 512 MiB EFI system partition, FAT32 | Remaining space, root filesystem |
| Legacy BIOS | 2 MiB BIOS boot partition, no filesystem | Remaining space, root filesystem |

Warning: these commands erase the partition table on `$disk`. Check the disk
name from `lsblk` twice before you run them.

### UEFI layout

A UEFI system needs a small EFI system partition (ESP) formatted as FAT32 and a
root partition for XenzmilOS. This layout creates a 512 MiB ESP and uses the
remaining space for the root partition:

```sh
sgdisk --clear "$disk"
sgdisk --new=1:0:+512M --typecode=1:ef00 --change-name=1:EFI "$disk"
sgdisk --new=2:0:0 --typecode=2:8300 --change-name=2:xenzmil-root "$disk"
partprobe "$disk"
lsblk -o NAME,SIZE,TYPE,FSTYPE,MOUNTPOINT "$disk"
```

`sgdisk --clear` removes the old partition table. `--new=1:0:+512M` creates the
first partition from the start of the disk with a size of 512 MiB.
`--typecode=1:ef00` marks it as an EFI system partition. The second partition
uses all remaining space and has type `8300` (Linux filesystem).

### Legacy BIOS layout

A Legacy BIOS system needs a small BIOS boot partition instead of an EFI system
partition. This layout creates a 2 MiB BIOS boot partition and uses the
remaining space for the root partition:

```sh
sgdisk --clear "$disk"
sgdisk --new=1:0:+2M --typecode=1:ef02 --change-name=1:BIOS-boot "$disk"
sgdisk --new=2:0:0 --typecode=2:8300 --change-name=2:xenzmil-root "$disk"
partprobe "$disk"
lsblk -o NAME,SIZE,TYPE,FSTYPE,MOUNTPOINT "$disk"
```

The BIOS boot partition stores the first stage of GRUB. It is not formatted
with a filesystem and is not mounted.

You can use `cfdisk`, `fdisk`, or `parted` instead of `sgdisk` if you prefer.
They are all included in the live image. For a menu-driven tool, run
`cfdisk "$disk"`, create the two partitions from the table above, and write the
new partition table. The partition types and sizes must match the layout
above.

### Optional swap

Swap is optional. If you want swap, create a swap partition before the root
partition, or create a swap file later. A swap partition is formatted and
enabled like this:

```sh
mkswap /dev/vda3
swapon /dev/vda3
```

Add its UUID to `/etc/fstab` later, just like the root partition. The rest of
this guide assumes only an EFI (or BIOS boot) partition and a root partition.

## 3. Create filesystems and mount the target

### Choose the root filesystem

A filesystem decides how files are stored on the root partition. This guide
uses ext4 for the root filesystem. ext4 is the default choice on XenzmilOS: the
live image includes `mkfs.ext4` and `fsck.ext4` from e2fsprogs, and the
XenzmilOS kernel supports ext4, XFS, and Btrfs.

| Filesystem | Live image tools | When to use it |
| --- | --- | --- |
| ext4 | `mkfs.ext4`, `fsck.ext4` included | Default; simplest choice |
| XFS | `mkfs.xfs`, `xfs_repair` included | Use `mkfs.xfs -f -L xenzmil-root "$part2"` |
| Btrfs | `mkfs.btrfs` included | Use `mkfs.btrfs -f -L xenzmil-root "$part2"` |

The live image includes `mkfs.xfs` and `mkfs.btrfs`. This guide uses ext4 as
shown here; if you choose another filesystem, use its tools to format the
partition and replace `ext4` with its type in the `/etc/fstab` step later.

Format the root partition with ext4:

```sh
mkfs.ext4 -F -L xenzmil-root "$part2"
```

`-F` forces creation of a new filesystem on the partition. `-L xenzmil-root`
sets the filesystem label to `xenzmil-root`. Warning: formatting destroys all
data on the partition.

Mount the root partition first, then create the mount points inside it:

```sh
mkdir -p /mnt/xenzmil
mount "$part2" /mnt/xenzmil
mkdir -p /mnt/xenzmil/boot/grub
```

Mounting the root partition first makes sure the new directories are created on
the target disk and not on the live RAM filesystem.

### Format and mount the EFI system partition (UEFI only)

Skip this step on Legacy BIOS. On UEFI, format the EFI system partition as
FAT32 and mount it at `/boot/efi` inside the target root:

```sh
mkfs.vfat -F 32 -n EFI "$part1"
mkdir -p /mnt/xenzmil/boot/efi
mount "$part1" /mnt/xenzmil/boot/efi
```

UEFI firmware reads FAT32 from the ESP. The label `EFI` is optional but makes
the partition easy to recognize.

Check the mounted layout:

```sh
findmnt /mnt/xenzmil
lsblk -f "$disk"
```

At this point the target root is mounted, and on UEFI the ESP is mounted at
`/mnt/xenzmil/boot/efi`.

## 4. Prepare the target root

The live image contains a seed compiler, package tools, and an offline snapshot
of the package recipes and index. Copy them into the target root so XenzmilOS
can build packages from source both during this install and after boot.

### Copy the seed tools and recipe snapshot

```sh
mkdir -p /mnt/xenzmil/var/cache/xenz/pkgs /mnt/xenzmil/var/db/xenz/provided \
  /mnt/xenzmil/usr/bin /mnt/xenzmil/usr/libexec/packagepatch \
  /mnt/xenzmil/usr/libexec/xenz
cp -a /var/cache/xenz/pkgs/. /mnt/xenzmil/var/cache/xenz/pkgs/
cp -a /usr/bin/packagepatch /mnt/xenzmil/usr/bin/
cp -a /usr/libexec/packagepatch/. /mnt/xenzmil/usr/libexec/packagepatch/
cp -a /usr/libexec/xenz/bootstrap /mnt/xenzmil/usr/libexec/xenz/bootstrap
```

`/var/cache/xenz/pkgs` holds the offline recipe snapshot and index. The
bootstrap directory holds the seed C and C++ compiler and linker from the live
image. The target system uses this seed compiler until you install the native
binutils, glibc, and GCC recipes with `--chroot`.

### Copy the documentation

Copy the OS docs and the separate package manager docs into the target root so
they are available after you boot the installed system:

```sh
mkdir -p /mnt/xenzmil/usr/share/doc/xenzmil /mnt/xenzmil/usr/share/doc/xenz-util
cp -a /usr/share/doc/xenzmil/. /mnt/xenzmil/usr/share/doc/xenzmil/
cp -a /usr/share/doc/xenz-util/. /mnt/xenzmil/usr/share/doc/xenz-util/
```

### Create the merged `/usr` layout

XenzmilOS uses a merged `/usr` layout. The top-level directories are symlinks
into `/usr`:

```sh
mkdir -p /mnt/xenzmil/usr/bin /mnt/xenzmil/usr/sbin /mnt/xenzmil/usr/lib
ln -sfn usr/bin /mnt/xenzmil/bin
ln -sfn usr/sbin /mnt/xenzmil/sbin
ln -sfn usr/lib /mnt/xenzmil/lib
ln -sfn lib /mnt/xenzmil/lib64
ln -sfn lib /mnt/xenzmil/usr/lib64
```

### Copy the seed runtime libraries and headers

Copy the runtime libraries, headers, `ldd`, and `ldconfig` from the seed
compiler sysroot. These files let the target link and run programs before the
glibc recipe is installed:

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

### Add compiler and helper tool symlinks

Create the common tool names in the target root so recipes can call `gcc`,
`g++`, `ld`, and related tools:

```sh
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
```

### Mark seed build tools as provided

Some base recipes depend on the build tools that are part of the seed
environment, such as GCC, glibc, autoconf, and gperf. Create provided markers
for them while the base packages are installed. Without these markers, the
dependency resolver can stop on bootstrap cycles or try to build the toolchain
before the system can build it.

```sh
for package_id in dev-lang/perl dev-lang/python dev-vcs/git net-misc/curl \
  sys-apps/bash sys-apps/coreutils sys-apps/grep sys-apps/sed \
  sys-devel/autoconf sys-devel/automake sys-devel/binutils sys-devel/bison \
  sys-devel/cmake sys-devel/flex sys-devel/gcc sys-devel/gettext \
  sys-devel/gperf sys-devel/libtool sys-devel/m4 sys-devel/make \
  sys-devel/meson sys-devel/ninja sys-devel/patch sys-devel/pkgconf \
  sys-devel/texinfo sys-libs/glibc sys-libs/libstdc++; do
  category=${package_id%%/*}
  name=${package_id#*/}
  mkdir -p "/mnt/xenzmil/var/db/xenz/provided/$category"
  printf 'provided by the seed environment during manual install\n' \
    > "/mnt/xenzmil/var/db/xenz/provided/$category/$name"
done
```

Xenz removes a provided marker when the package is installed from source. The
markers cover only the seed environment; they are not a substitute for
installing the base packages.

### Write the target configuration

Create the target configuration files. Xenz reads them from the target root
when it builds packages for that root.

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

Set `MAKEOPTS` to a conservative value for the VM (for example `-j2` with
2 virtual CPUs). The kernel and GRUB recipes also use the CPU count reported by
`getconf`, so configure the VM's CPU count before installation. The `[repos]`
section points to the upstream repositories and the offline snapshot.
`make.conf` selects the seed compiler paths. The kernel package recipe pins
Linux 7.4; keep the displayed `[kernel] version` in sync with that recipe if
you change the recipe later. After installing the native toolchain recipes,
change `CC`, `CXX`, and `LD` to `gcc`, `g++`, and `ld`.

## 5. Install the base system

The base packages are built from source. Xenz resolves build and runtime
dependencies automatically and installs dependencies before the package you
request. A package that already has an installed manifest is skipped, so if a
build fails, fix the error and run the loop again.

Install the base package set. Because `set -e` was enabled in step 1, the
loop stops immediately if any package fails; fix that error before continuing.
Already installed packages are skipped when you rerun the loop.

```sh
for package in \
  sys-libs/zlib sys-libs/xz sys-libs/zstd sys-libs/bzip2 sys-libs/ncurses \
  sys-libs/readline sys-libs/libffi sys-libs/libuuid sys-libs/libcap \
  sys-libs/gdbm sys-libs/sqlite sys-libs/attr sys-libs/acl sys-libs/libxcrypt \
  sys-libs/openssl sys-libs/pam sys-libs/libyaml sys-libs/popt sys-libs/tzdata \
  dev-libs/libnl sys-devel/make sys-devel/m4 sys-devel/autoconf \
  sys-devel/automake sys-devel/flex sys-devel/bison sys-devel/patch \
  sys-devel/texinfo sys-devel/libtool sys-devel/gettext sys-devel/meson \
  sys-devel/ninja sys-devel/pkgconf sys-kernel/linux-headers sys-kernel/linux \
  sys-kernel/wireless-regdb sys-apps/dash sys-apps/bash sys-apps/coreutils \
  sys-apps/debianutils sys-apps/gawk sys-apps/zstd sys-apps/file \
  sys-apps/less sys-apps/kbd \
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

This step compiles many packages, including the kernel, and can take a long
time. Do not interrupt a package build. To install additional packages later,
use `xenz pkg --install <category/package> --root=/mnt/xenzmil`. General package
manager usage is documented in the `xenz-util` repository, not in this guide.

## 6. Configure the base system

### Copy account, PAM, console, and service files

The live image has configuration files and OpenRC service scripts that the
base recipes do not install. Copy them into the target root:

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

The account files define `root` and the service accounts. `/etc/pam.d` and
`/etc/profile.d` supply login and shell configuration. The `udev` and `dhcpcd`
service scripts are not installed by their recipes, so they are copied from the
live image. `busybox` provides `cpio`, which `dracut` needs when it builds the
initramfs. The `sh` link selects Dash, and the `getty` link points to util-linux
`agetty`, which the OpenRC getty service uses.

### Set the hostname

```sh
printf '%s\n' xenzmil > /mnt/xenzmil/etc/hostname
```

If you want a different hostname, change `xenzmil` and the `hostname` setting
in `/mnt/xenzmil/etc/xenz/xenz.conf` to match.

### Set the timezone

The `sys-libs/tzdata` package installs the timezone database under
`/usr/share/zoneinfo`. Replace `Europe/Berlin` with your region and city from
`ls /mnt/xenzmil/usr/share/zoneinfo/`:

```sh
rm -f /mnt/xenzmil/etc/localtime
ln -sf /usr/share/zoneinfo/Europe/Berlin /mnt/xenzmil/etc/localtime
printf '%s\n' Europe/Berlin > /mnt/xenzmil/etc/timezone
```

The link target is absolute, so it is valid inside the booted target root. The
package installs `/etc/localtime` as the `Factory` zone by default; deleting it
first prevents a stale file from being kept.

### Write `/etc/fstab`

`/etc/fstab` tells the system which filesystems to mount at boot. Use
filesystem UUIDs instead of kernel device names, because device names can
change between boots.

For UEFI, write both the root and EFI entries:

```sh
root_uuid=$(blkid -s UUID -o value "$part2")
esp_uuid=$(blkid -s UUID -o value "$part1")
cat > /mnt/xenzmil/etc/fstab <<EOF
/dev/disk/by-uuid/$root_uuid  /          ext4  defaults  0 1
/dev/disk/by-uuid/$esp_uuid   /boot/efi  vfat  defaults  0 2
EOF
```

For Legacy BIOS, write only the root entry:

```sh
root_uuid=$(blkid -s UUID -o value "$part2")
cat > /mnt/xenzmil/etc/fstab <<EOF
/dev/disk/by-uuid/$root_uuid  /  ext4  defaults  0 1
EOF
```

If you made a swap partition in step 2, add its entry now. Set `swap_part` to
the swap partition name for your disk:

```sh
swap_part=/dev/vda3
swap_uuid=$(blkid -s UUID -o value "$swap_part")
printf '/dev/disk/by-uuid/%s  none  swap  sw  0 0\n' "$swap_uuid" \
  >> /mnt/xenzmil/etc/fstab
```

### Check the base system files

Verify that the base links and key files exist before you continue:

```sh
ls -l /mnt/xenzmil/bin/sh /mnt/xenzmil/usr/bin/xenz \
  /mnt/xenzmil/usr/sbin/agetty /mnt/xenzmil/usr/share/zoneinfo/UTC
readlink /mnt/xenzmil/etc/localtime
cat /mnt/xenzmil/etc/fstab
```

The `sh` link must point to `dash`, `xenz` must exist, and the timezone link
must point to the zone you selected.

## 7. Configure the kernel and bootloader

### Install the kernel image

The `sys-kernel/linux` recipe installs the kernel image and modules under
`/usr/lib/modules/<release>/`. Find the installed kernel release and copy the
kernel image to `/boot/vmlinuz-linux`:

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
```

Check that `kernel_release` is not empty before you continue. If the value is
blank, stop here: the kernel package did not install its image successfully.

### Build the initramfs

The initramfs loads the modules and mounts the root filesystem before OpenRC
starts. Bind mount the kernel virtual filesystems into the target root, then
run `dracut` inside a chroot:

```sh
for mount_point in dev proc sys; do
  mkdir -p "/mnt/xenzmil/$mount_point"
  mount --bind "/$mount_point" "/mnt/xenzmil/$mount_point"
done
chroot /mnt/xenzmil /bin/sh -c "dracut --force --kver '$kernel_release' /boot/initramfs-linux.img"
```

The initramfs is written to `/boot/initramfs-linux.img`. If dracut reports
missing devices or mount information, verify that all three bind mounts
succeeded and that the target contains `/usr/lib/modules/$kernel_release`.

### Write the GRUB configuration

Write a simple GRUB menu that boots the kernel and initramfs from the root
filesystem UUID:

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

The `search` line finds the root partition by UUID, so the menu does not depend
on the disk's device name.

### Install GRUB

Choose the commands for the firmware of the target machine. The chroot sees
the target root, including the bind-mounted `/dev`, `/proc`, and `/sys`.

For UEFI, install the x86-64 EFI loader to the EFI system partition:

```sh
chroot /mnt/xenzmil grub-install --target=x86_64-efi \
  --efi-directory=/boot/efi --bootloader-id=XenzmilOS --no-nvram
mkdir -p /mnt/xenzmil/boot/efi/EFI/BOOT
cp /mnt/xenzmil/boot/efi/EFI/XenzmilOS/grubx64.efi \
  /mnt/xenzmil/boot/efi/EFI/BOOT/BOOTX64.EFI
cp /mnt/xenzmil/boot/grub/grub.cfg /mnt/xenzmil/boot/efi/EFI/BOOT/grub.cfg
```

`--no-nvram` installs the EFI loader on the disk and leaves the firmware boot
entries unchanged. The fallback copy at `EFI/BOOT/BOOTX64.EFI` lets firmware
boot the disk even without a firmware entry. Some firmware needs a boot entry;
use `efibootmgr` if your firmware does not find the fallback path.

For Legacy BIOS, install GRUB to the disk:

```sh
chroot /mnt/xenzmil grub-install --target=i386-pc \
  --boot-directory=/boot "$disk"
```

### Check the boot files

Before you reboot, verify that the kernel, initramfs, GRUB menu, and boot
files exist:

```sh
ls -l /mnt/xenzmil/boot/vmlinuz-linux /mnt/xenzmil/boot/initramfs-linux.img \
  /mnt/xenzmil/boot/grub/grub.cfg
```

On UEFI, also check the fallback loader:

```sh
ls -l /mnt/xenzmil/boot/efi/EFI/BOOT/BOOTX64.EFI
```

## 8. Finish and reboot

Set the root password and enable the boot services inside the target root:

```sh
chroot /mnt/xenzmil /bin/bash
```

Inside the chroot, set the root password, enable the boot services, and create
a user account:

```sh
passwd root
useradd -m -s /bin/bash -G wheel,video,audio,plugdev yourname
passwd yourname
rc-update add udev sysinit
rc-update add dhcpcd default
exit
```

Replace `yourname` with your user name. The `wheel`, `video`, `audio`, and
`plugdev` groups come from the account files copied from the live image.

The `agetty.tty1` and `agetty.ttyS0` login services are already in the
`default` runlevel from the OpenRC recipe.

Unmount the target filesystems in reverse order, then reboot:

```sh
for mount_point in dev proc sys; do
  umount "/mnt/xenzmil/$mount_point"
done
umount /mnt/xenzmil/boot/efi 2>/dev/null || true
umount /mnt/xenzmil
sync
reboot
```

On Legacy BIOS, skip the `/boot/efi` unmount. Remove the installation media
before the machine boots again. The system should boot from the target disk and
show a login prompt.

After the system boots, log in as `root`. Additional packages can be installed
from source with the `xenz` package manager. See the `xenz-util` documentation
for package management, repositories, and configuration.

## 9. After the first boot

Log in as `root` at the console. Check that the system booted the expected
kernel, has a network address, and uses the timezone you selected:

```sh
uname -r
ip addr
ip route
date
```

If `dhcpcd` did not start, start it with `rc-service dhcpcd start`. To write
the system clock to the hardware clock, run `hwclock --systohc`.

The installed system starts with the seed compiler copied from the live image.
Additional packages build against the seed compiler and the installed
libraries.

### Generations and boot updates

After you change packages or the kernel, create a system generation:

```sh
xenz gen --create
```

When `/boot/vmlinuz-linux` exists, `xenz gen --create` saves the kernel release
and kernel command line in the generation, regenerates
`/boot/initramfs-linux.img` with `dracut`, and rewrites
`/boot/grub/grub.cfg` with one menu entry per generation. Each entry has a
`xenz.generation=<name>` kernel argument, and the new generation becomes the
GRUB default. The EFI menu copies are updated when they exist.

To select an older generation, run:

```sh
xenz gen --list
xenz gen --rollback=1 --soft
```

`--soft` keeps the previous generation as `saved-<timestamp>`. A `--hard`
rollback removes newer generations. Reboot after a rollback to boot the
selected generation. See `docs/cli.md` in the `xenz-util` manual for all
options and failure behavior.

### Optional: build the native toolchain

The installed system starts with the seed compiler. To replace it with a
toolchain built with the target's own compiler, install the bootstrap recipes
and then build glibc, binutils, and GCC with `--chroot`:

```sh
xenz pkg --install sys-devel/binutils-bootstrap
xenz pkg --install sys-devel/gcc-bootstrap
xenz pkg --install sys-libs/glibc --chroot
xenz pkg --install sys-devel/binutils --chroot
xenz pkg --install sys-devel/gcc --chroot
```

After the native compiler is installed, change `CC`, `CXX`, and `LD` in
`/etc/xenz/build/make.conf` from the seed compiler paths to `/usr/bin/gcc`,
`/usr/bin/g++`, and `/usr/bin/ld`. This step is optional, takes a long time, and
is not required for normal package installation.
