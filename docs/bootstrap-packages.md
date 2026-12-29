# Packages needed for a first Xenzmil install

This is the package-recipe checklist for a minimal, bootable, source-buildable
Xenzmil system. It does not include a desktop. Add each recipe under
`xenz-pkg-repo/<category>/<name>/` with `pkg_config.yml` and
`dependencies.yml`. Keep package build commands compatible with the Xenz
`DESTDIR` staging directory and declare direct build and runtime dependencies.

## Already present in the package repository

The current checkout has recipes for:

- `dev-lang/perl`, `dev-lang/python`
- `sys-apps/bash`, `sys-apps/coreutils`, `sys-apps/dash`, `sys-apps/diffutils`,
  `sys-apps/file`, `sys-apps/findutils`, `sys-apps/grep`, `sys-apps/gzip`,
  `sys-apps/kbd`, `sys-apps/kmod`, `sys-apps/less`, `sys-apps/openrc`,
  `sys-apps/procps`, `sys-apps/sed`, `sys-apps/tar`, `sys-apps/which`,
  `sys-apps/zstd`
- `sys-devel/autoconf`, `sys-devel/automake`, `sys-devel/m4`,
  `sys-devel/make`, `sys-devel/meson`, `sys-devel/ninja`,
  `sys-devel/pkgconf`
- `sys-libs/acl`, `sys-libs/attr`, `sys-libs/bzip2`, `sys-libs/expat`,
  `sys-libs/gdbm`, `sys-libs/libcap`, `sys-libs/libffi`, `sys-libs/libuuid`,
  `sys-libs/libxcrypt`, `sys-libs/libyaml`, `sys-libs/ncurses`,
  `sys-libs/openssl`, `sys-libs/pam`, `sys-libs/readline`, `sys-libs/sqlite`,
  `sys-libs/xz`, `sys-libs/zlib`, and `sys-libs/zstd`.

These are source recipes, not binary packages. The live ISO builds these
recipes directly into the live root filesystem with the x86-64 seed compiler;
it currently does not contain Xenz `.tar.zst` package archives.

## Add first: compiler and build tools

These are required before Xenz can compile the rest of the base system:

- `sys-devel/binutils`
- `sys-devel/gcc` (C and C++, with shared libgcc and target headers)
- `sys-libs/glibc`
- `sys-kernel/linux-headers`
- `sys-devel/cmake`
- `sys-devel/llvm` with Clang and LLD enabled, for the alternate compiler the
  live development environment is meant to carry
- `sys-devel/libtool`, `sys-devel/bison`, `sys-devel/flex`,
  `sys-devel/texinfo`, `sys-devel/gettext`, `sys-devel/patch`, and
  `sys-apps/gawk`
- `sys-libs/gmp`, `sys-libs/mpfr`, `sys-libs/mpc`, and `sys-libs/isl` for GCC

The ISO carries Buildroot's x86-64 glibc cross compiler as the temporary seed.
Its GCC and G++ wrappers are at
`/usr/libexec/xenz/bootstrap/host/bin/x86_64-buildroot-linux-gnu-gcc` and
`x86_64-buildroot-linux-gnu-g++`. Buildroot's host binutils and GCC executables
are rebuilt against the ISO's glibc sysroot. Both compilers were verified in a
generic `qemu64` VM by compiling and running test programs. The GCC recipe
cannot compile the first GCC without an existing compiler. Build the target
toolchain from Xenz recipes, then switch package builds to the target's native
compiler.

Make the first toolchain recipes explicit so normal package builds never use
the seed compiler:

- `sys-devel/binutils-bootstrap`, built with the ISO compiler and installed
  into the bootstrap build root
- `sys-devel/gcc-bootstrap`, configured as a stage-one compiler without target
  libc headers
- `sys-kernel/linux-headers`, installed into the target sysroot
- `sys-libs/glibc`, built with the stage-one compiler and Linux headers
- `sys-devel/binutils` and `sys-devel/gcc`, the final native target tools

The bootstrap compiler paths belong in package-specific toolchain overrides
for the two `*-bootstrap` recipes. The final recipes must use the compiler
from the target build root. The Xenz package builder still needs to provide
the stage ordering and isolated sysroot handling before this sequence can run.

## Add next: base commands and archive support

- `sys-apps/git` for `xenz sync` and source checkout

The `sys-apps/tar`, `gzip`, `findutils`, `grep`, `sed`, `diffutils`, and
`which` recipes are already present. `sys-apps/tar` can use `sys-apps/zstd`
for zstd archives.

Declare `zstd` as both a runtime dependency of Xenz and an archive tool. Keep
the live ISO package cache format and Xenz archive reader on the same zstd
compression settings.

## Add for a bootable installed system

- `sys-kernel/linux`, with x86-64 storage, filesystem, input, and network
  drivers enabled; kernel modules must install under `/usr/lib/modules/<release>`
- `sys-kernel/linux-firmware` for common physical hardware
- `sys-apps/kmod` for kernel module loading
- `sys-apps/dracut` for initramfs generation
- `sys-boot/grub` with both `i386-pc` and `x86_64-efi` platform files
- `sys-apps/util-linux`, `sys-apps/e2fsprogs`, and `sys-apps/dosfstools` for
  inspection and formatting of common install filesystems
- `sys-apps/shadow` for accounts and password tools
- `sys-apps/eudev` for device discovery
- `sys-apps/dhcpcd`, `sys-apps/iproute2`, `sys-apps/iputils`, and
  `sys-apps/wpa_supplicant` for wired and wireless networking
- `sys-apps/ca-certificates` for verified HTTPS repository access
- `sys-apps/xenz`, built from the sibling `xenz-util` source, so an installed
  system can update its own package manager

`sys-apps/openrc`, `sys-apps/dash`, and the core shell/library recipes already
exist. The OpenRC recipe builds with `sys-devel/meson`, installs
`/sbin/init -> openrc-init`, and starts getty services on `tty1` and `ttyS0`.
The live ISO boots through OpenRC to a login prompt in QEMU. The base set now
also contains `sys-apps/kbd`, `sys-apps/kmod`, and `sys-apps/procps` for the
keyboard, module, and sysctl boot services.

## Add for the desktop-capable ISO

These can follow the first bootable base; they are not required to get a shell
and networking:

- `sys-libs/libdrm`, `media-libs/mesa`, and `dev-libs/libinput`
- `gui-libs/wayland`, `gui-libs/wayland-protocols`, and `gui-libs/wlroots`
- `x11-base/xorg-server` and `x11-libs` for X11 compatibility
- `sys-apps/dbus` and `sys-apps/elogind` for desktop session services without
  systemd
- `media-sound/pipewire`, `media-sound/alsa-lib`, and `media-sound/wireplumber`
- a desktop environment and its terminal, display manager, fonts, and themes
- split graphics drivers into explicit `drivers/mesa`, `drivers/wayland-nvidia`,
  and `drivers/x11-nvidia` packages as the specs require

## Build order

Use this dependency order for the first usable base:

1. Build `binutils-bootstrap` and `gcc-bootstrap` with the ISO seed compiler;
   install Linux headers and build glibc with the stage-one compiler.
2. Build the final binutils and GCC, then make, Meson, Ninja, CMake, and the
   Autotools support tools.
3. Build zlib, zstd, xz, bzip2, ncurses, readline, OpenSSL, libffi, libcap,
   libxcrypt, libyaml, and the remaining direct libraries.
4. Build coreutils, bash, dash, tar, Git, OpenRC, kmod, dracut, util-linux,
   eudev, networking tools, the kernel, firmware, and GRUB.
5. Build Xenz, sync the mainline index and recipes, then install and configure
   the base system on the manually mounted target root.

The current Xenz command builds and installs the existing recipes into a target
root with a staged `DESTDIR`, and the live ISO uses that path for its base
userland. The recipes listed above as missing, isolated build chroots, and a
native target toolchain still need to be implemented. Do not use this list as
a claim that a package recipe, dependency, or target system is already
working; it is the inventory needed to complete that path.
