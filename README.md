# XenzmilOS

This repository has the Buildroot based live image, kernel configuration,
boot menu, and root filesystem overlay. The unified `xenz` command is built
from the sibling `xenz-util` repository through this external Buildroot tree.

XenzmilOS is the `mainline` rolling channel. It tracks the moving package and
index repositories, pins stable upstream releases per package, and rebuilds
from source when configuration changes. Version `0.1` identifies this
install-media snapshot; it is not a fixed-support release.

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
If a block device carries an ext4 filesystem labeled `xenzmil-persist`, the
live boot uses it for the writable overlay instead of tmpfs, so files survive
a reboot.
OpenRC runs `udev` in `sysinit` and `dhcpcd` in `default` so devices and
network come up automatically. This keeps the GRUB initrd small.

The image provides a live OpenRC system built from `xenz-pkg-repo` with the
target x86-64 seed compiler. It includes the base userland: Bash, coreutils,
Dash, findutils, gawk, grep, sed, diffutils, file, less, tar, gzip, zstd,
nano, xenz, packagepatch, Git, curl, ca-certificates, and the build tools
(autoconf, automake, bison, flex, gettext, libtool, m4, make, Meson, Ninja,
patch, pkgconf, texinfo, Python, Perl, Lua, and CMake). Disk and filesystem
tools are util-linux (`cfdisk`, `fdisk`, `lsblk`, `blkid`), e2fsprogs,
dosfstools (`mkfs.vfat`), gptfdisk (`sgdisk`, `gdisk`, `cgdisk`, `fixparts`),
parted, and popt. Networking uses dhcpcd, iproute2, iputils, wpa_supplicant,
and libnl. Init and boot use OpenRC with active `udev` and `dhcpcd` services,
shadow, PAM, eudev, kbd, kmod, dracut, GRUB, the Linux kernel, and Linux
headers. The live root also carries Linux firmware for common x86-64 hardware, a broader kernel
configuration (storage, USB, DRM graphics, HDA/USB audio, Ethernet, Wi-Fi, and
Bluetooth drivers), and the Wayland and X11 desktop stack: Wayland, wlroots,
Sway, Hyprland, Foot, swaybg, Mesa, PipeWire, WirePlumber, the font stack,
Xorg server, X11 libraries, and the input driver. Sway ricing tools (Waybar,
wofi, grim, slurp, wl-clipboard, mako, swaylock, swayidle, wlogout,
brightnessctl, playerctl) and Hyprland companions (hyprlock, hypridle,
hyprpicker) are included. Hardware tools include pciutils and lm-sensors.
LLVM is built for Mesa during the image build, then left out of
the live root because its tools and static libraries are large. Build work
directories, documentation, Python test files, and non-x86 firmware also stay
out of the live root. The ISO is about 1.2 GiB. `xenz sync` can advance the configured repository checkouts
along their upstream branches, and `xenz pkg --install` builds and installs
recipes into a target root. Local overlay recipes override target root recipes,
`--chroot` runs package build steps inside the target root, and `xenz gen
--create` snapshots the installed state with deduplicated file content. XenzmilOS is installed manually from the live image; there is no disk
installer. The live image includes `/etc/xenz/xenz.conf` and
`/etc/xenz/build/make.conf` for package builds. `xenz` creates those files
with defaults when they are missing. The native
toolchain recipes for binutils, glibc, and GCC and the bootstrap recipes for
binutils and GCC are present in `xenz-pkg-repo`. Still missing: an automatic
command for the full native bootstrap sequence, alternative init switching,
binary package archives, and generation based GRUB entries.

See [the setup guide](docs/setup.md) for how to boot and use the live image,
and [the bootstrap package checklist](docs/bootstrap-packages.md) for the
missing recipes needed for a first installed system and the intended build
order.
