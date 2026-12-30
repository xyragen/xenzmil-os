# XenzmilOS

This repository owns the Buildroot based live image, kernel configuration,
boot menu, and root filesystem overlay. The unified `xenz` command is built
from the sibling `xenz-util` repository through this external Buildroot tree.

XenzmilOS is the `mainline` rolling channel. It tracks the moving package and
index repositories and is intended to carry unstable updates. Version `0.1`
identifies this install-media snapshot; it is not a fixed-support release.

Build the x86-64 ISO with:

```sh
./scripts/build-iso.sh
```

The build uses the pinned Buildroot 2026.11 commit and creates
`xenzmil-os-x86_64-mainline0.1.iso`. Its GRUB image contains both BIOS and
x86-64 UEFI boot entries and boots on the video and `ttyS0` serial consoles.
The root filesystem is stored as a compressed squashfs image at
`/x86_64/airootfs.sfs`. The kernel and initramfs use the standard boot paths
`/boot/vmlinuz-linux` and `/boot/initramfs-linux.img`.
`/boot/grub/grub.cfg` and `/boot/grub/grub-eltorito.img` provide BIOS boot, and
`/EFI/BOOT/BOOTx64.EFI` provides x86-64 UEFI boot. `/docs` holds the README,
the setup guide, and the quick install guide. A small static initramfs
(`board/xenzmil/live-init.c`) mounts the image read-only through a loop
device, layers a tmpfs overlay over it, and starts OpenRC in the merged root.
OpenRC runs `udev` in `sysinit` and `dhcpcd` in `default` so devices and
network come up automatically. This keeps the GRUB initrd small.

The image provides a live OpenRC system with the base userland built from
`xenz-pkg-repo` with the target x86-64 seed compiler. It keeps only the
packages needed to install the system: Bash, coreutils, Dash, findutils, gawk,
grep, sed, diffutils, file, less, tar, gzip, zstd, nano, xenz, packagepatch,
Git, curl, ca-certificates, `xenz` package metadata, and the build tools
(autoconf, automake, bison, flex, gettext, libtool, m4, make, Meson, Ninja,
patch, pkgconf, texinfo, Python, Perl, and Lua). Disk and filesystem tools are
util-linux (`cfdisk`, `fdisk`, `lsblk`, `blkid`), e2fsprogs, dosfstools
(`mkfs.vfat`), gptfdisk (`sgdisk`, `gdisk`, `cgdisk`, `fixparts`), parted, and
popt. Networking uses dhcpcd, iproute2, iputils, wpa_supplicant, and libnl.
Init and boot use OpenRC with active `udev` and `dhcpcd` services, shadow,
PAM, eudev, kbd, kmod, dracut, GRUB, the
Linux kernel, Linux headers, and the wireless regulatory database. The
desktop stack, LLVM, and firmware files other than the regulatory database
are not included. `xenz sync` can advance the configured repository checkouts
along their upstream branches, and `xenz pkg --install` builds and installs
recipes into a target root. Isolated build chroots, binary package archives,
generation based GRUB entries, a graphical desktop, and the remaining
bootstrap recipes are still being implemented.

See [the setup guide](docs/setup.md) for how to boot and use the live image,
and [the bootstrap package checklist](docs/bootstrap-packages.md) for the
missing recipes needed for a first installed system and the intended build
order.
