# XenzmilOS

This repository contains the Buildroot based live image, kernel configuration,
boot menu, root filesystem overlay, and operating system documentation for
XenzmilOS.

XenzmilOS is the `mainline` rolling channel. It tracks the moving package and
index repositories, pins stable upstream releases per package, and rebuilds
from source when configuration changes. Version `0.1` identifies this
install-media snapshot; it is not a fixed-support release.

## Documentation

- [docs/quick-install.md](docs/quick-install.md) - installation guide for
  preparing a disk and installing the base system.
- [docs/setup.md](docs/setup.md) - booting and using the live image.
- [docs/iso.md](docs/iso.md) - details of the live ISO build.

Documentation for the `xenz` package manager lives in the sibling `xenz-util`
repository:

- `xenz-util/README.md`
- `xenz-util/docs/usage.md`
- `xenz-util/docs/cli.md`
- `xenz-util/docs/configuration.md`
- `xenz-util/docs/package-index.md`

## Build the live ISO

The build needs the Buildroot host tools, CMake, GNU C and C++ compilers, Lua,
Git, rsync, and the sibling `xenz-util`, `xenz-pkg-repo`, `xenzmil-index`, and
`pakpatch` checkouts. Set `JOBS` to override the parallel build count.

Build the x86-64 ISO with:

```sh
./scripts/build-iso.sh
```

The build uses the pinned Buildroot 2026.11 commit and creates
`xenzmil-os-x86_64-mainline0.1.iso` in the repository root.

## Live image layout

The ISO boots on both BIOS and x86-64 UEFI systems. Its GRUB menu entry boots
on the video console and the `ttyS0` serial console. The root filesystem is
stored as a compressed squashfs image at `/x86_64/airootfs.sfs`.

The standard boot paths are:

- `/boot/vmlinuz-linux` - live kernel image
- `/boot/initramfs-linux.img` - live initramfs
- `/boot/grub/grub.cfg` and `/boot/grub/grub-eltorito.img` - BIOS boot
- `/EFI/BOOT/BOOTx64.EFI` and `/EFI/BOOT/grub.cfg` - x86-64 UEFI boot

The initramfs is a small static program (`board/xenzmil/live-init.c`) that
mounts the squashfs through a loop device, layers a writable overlay, and
starts OpenRC in the merged `/usr` root. If no writable overlay disk is found,
the overlay is in RAM and changes are lost on reboot. A block device with an
ext4 filesystem labeled `xenzmil-persist` is used as the writable overlay, so
live changes survive a reboot. See [docs/setup.md](docs/setup.md) for the
persistence steps.

OpenRC runs `udev` in `sysinit` and `dhcpcd` in `default`, so devices and the
network come up automatically.

## Live image contents

The live image is built from `xenz-pkg-repo` with the target x86-64 seed
compiler. It includes:

- The base userland: Bash, coreutils, Dash, findutils, gawk, grep, sed,
  diffutils, file, less, tar, gzip, zstd, and nano.
- Build tools: autoconf, automake, bison, flex, gettext, libtool, m4, make,
  Meson, Ninja, patch, pkgconf, texinfo, Python, Perl, Lua 5.4, Lua 5.5, and
  CMake.
- Disk and filesystem tools: util-linux (`cfdisk`, `fdisk`, `lsblk`, `blkid`),
  e2fsprogs, dosfstools (`mkfs.vfat`), gptfdisk (`sgdisk`, `gdisk`, `cgdisk`,
  `fixparts`), parted, xfsprogs (`mkfs.xfs`, `xfs_repair`), btrfs-progs
  (`mkfs.btrfs`), cryptsetup, LVM2 (`pvcreate`, `vgcreate`, `lvcreate`), and
  mdadm.
- Networking: dhcpcd, iproute2, iputils, wpa_supplicant, libnl, curl,
  ca-certificates, OpenSSH (`ssh`, `sshd`), BIND tools (`dig`, `nslookup`),
  nftables (`nft`), ethtool, iw, rfkill, bridge-utils (`brctl`), and iperf3.
- System tools: ccache, doas, eselect, acpid, chrony, man-db, man-pages,
  screen, tmux, htop, iotop, lsof, strace, and sysstat.
- Core extras: tzdata (`/usr/share/zoneinfo`), debianutils (`run-parts`,
  `installkernel`), and squashfs-tools (`mksquashfs`, `unsquashfs`).
- Boot and init: OpenRC, shadow, PAM, eudev, kbd, kmod, dracut, GRUB, and the
  Linux kernel and headers.
- Firmware for common x86-64 hardware.
- A Wayland and X11 desktop stack: Wayland, wlroots, Sway, Hyprland, Foot,
  swaybg, Mesa, PipeWire, WirePlumber, fonts, Xorg server, X11 libraries, and
  input and video drivers (amdgpu, nouveau, intel, vmware, vbox, vesa, and
  fbdev).
- Sway tools: Waybar, wofi, grim, slurp, wl-clipboard, mako, swaylock,
  swayidle, wlogout, brightnessctl, and playerctl.
- Hyprland tools: hyprlock, hypridle, and hyprpicker.
- Hardware tools: pciutils (`lspci`, `setpci`), lm-sensors, dmidecode,
  lshw, and smartmontools.

LLVM is built for Mesa during the ISO build and then removed from the live
root, along with build work directories, manuals, translations, Python test
files, and non-x86 firmware. The resulting ISO is about 1.2 GiB.

## Installation and package management

XenzmilOS has no disk installer. It is installed manually from the live image.
The live image includes the `xenz` package manager, an offline recipe and index
snapshot in `/var/cache/xenz/pkgs`, and the seed compiler under
`/usr/libexec/xenz/bootstrap/host/bin`.

Follow [docs/quick-install.md](docs/quick-install.md) to install the base system
on a disk. For package manager commands, configuration, and repository usage,
see the `xenz-util` documentation listed above.

The native toolchain recipes for binutils, glibc, and GCC and the bootstrap
recipes for binutils and GCC are present in `xenz-pkg-repo`. Still missing: an
automatic command for the full native bootstrap sequence, alternative init
switching, and binary package archives.
