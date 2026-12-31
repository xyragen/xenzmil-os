# Packages needed for a first Xenzmil install

This is the package-recipe checklist for a minimal, bootable, source-buildable
Xenzmil system. The live ISO now also builds the desktop stack and the
x86-64 firmware tree. Add each recipe under
`xenz-pkg-repo/<category>/<name>/` with `pkg_config.yml` and
`dependencies.yml`. Keep package build commands compatible with the Xenz
`DESTDIR` staging directory and declare direct build and runtime dependencies.

## Already present in the package repository

The current checkout has recipes for:

- `dev-lang/lua`, `dev-lang/perl`, `dev-lang/python`
- `dev-libs/glib`, `dev-libs/json-c`, `dev-libs/libdisplay-info`, `dev-libs/libevdev`, `dev-libs/libinput`, `dev-libs/libnl`, `dev-libs/pcre2`, `dev-libs/tllist`, `dev-libs/utf8proc`
- `dev-vcs/git`
- `gui-libs/wayland`, `gui-libs/wayland-protocols`, `gui-libs/wlroots`
- `gui-wm/sway`, `gui-apps/swaybg`, `gui-terminals/foot`
- `x11-drivers/xf86-input-libinput`
- `media-libs/mesa`
- `media-fonts/jetbrains-mono`
- `media-libs/cairo`, `media-libs/fcft`, `media-libs/fontconfig`, `media-libs/freetype`, `media-libs/fribidi`, `media-libs/gdk-pixbuf`, `media-libs/harfbuzz`, `media-libs/libpng`, `media-libs/pango`
- `media-sound/alsa-lib`, `media-sound/pipewire`, `media-sound/wireplumber`
- `x11-base/xorg-server`
- `x11-libs/libXau`, `x11-libs/libxcb`, `x11-libs/libXdmcp`, `x11-libs/libxkbcommon`, `x11-libs/pixman`, `x11-libs/xtrans`
- `x11-apps/xkbcomp`
- `x11-libs/libX11`, `x11-libs/libXcursor`, `x11-libs/libXext`, `x11-libs/libXfixes`, `x11-libs/libXi`, `x11-libs/libXinerama`, `x11-libs/libXrandr`, `x11-libs/libXrender`, `x11-libs/libXtst`, `x11-libs/libfontenc`, `x11-libs/libpciaccess`, `x11-libs/libxcvt`, `x11-libs/libxkbfile`, `x11-libs/libxshmfence`
- `x11-misc/util-macros`, `x11-misc/xkeyboard-config`, `x11-proto/xcb-proto`, `x11-proto/xorgproto`
- `sys-apps/bash`, `sys-apps/ca-certificates`, `sys-apps/coreutils`,
  `sys-apps/dash`, `sys-apps/diffutils`, `sys-apps/dbus`, `sys-apps/dhcpcd`,
  `sys-apps/dosfstools`, `sys-apps/dracut`, `sys-apps/e2fsprogs`,
  `sys-apps/elogind`, `sys-apps/eudev`, `sys-apps/file`, `sys-apps/findutils`, `sys-apps/gawk`,
  `sys-apps/gptfdisk`, `sys-apps/grep`,
  `sys-apps/gzip`, `sys-apps/hwdata`, `sys-apps/iproute2`, `sys-apps/iputils`, `sys-apps/kbd`,
  `sys-apps/kmod`, `sys-apps/less`, `sys-apps/nano`, `sys-apps/openrc`, `sys-apps/parted`,
  `sys-apps/procps`, `sys-apps/seatd`, `sys-apps/sed`, `sys-apps/shadow`, `sys-apps/tar`,
  `sys-apps/util-linux`, `sys-apps/which`, `sys-apps/wpa_supplicant`,
  `sys-apps/xenz`, `sys-apps/zstd`
- `sys-devel/autoconf`, `sys-devel/automake`, `sys-devel/bison`,
  `sys-devel/cmake`, `sys-devel/flex`, `sys-devel/gettext`, `sys-devel/libtool`,
  `sys-devel/llvm`, `sys-devel/m4`, `sys-devel/make`, `sys-devel/meson`,
  `sys-devel/ninja`, `sys-devel/patch`, `sys-devel/pkgconf`, `sys-devel/texinfo`,
  plus the native toolchain recipes `sys-devel/binutils`, `sys-devel/gcc`,
  and `sys-libs/glibc`, and the bootstrap recipes
  `sys-devel/binutils-bootstrap` and `sys-devel/gcc-bootstrap`
- `net-misc/curl`, `sys-boot/grub`, `sys-kernel/linux`,
  `sys-kernel/linux-firmware`, `sys-kernel/linux-headers`,
  `sys-kernel/wireless-regdb`
- `sys-libs/acl`, `sys-libs/attr`, `sys-libs/bzip2`, `sys-libs/expat`,
  `sys-libs/gdbm`, `sys-libs/gmp`, `sys-libs/isl`, `sys-libs/libcap`,
  `sys-libs/libdrm`, `sys-libs/libffi`, `sys-libs/libuuid`, `sys-libs/libxcrypt`,
  `sys-libs/libyaml`, `sys-libs/mpc`, `sys-libs/mpfr`, `sys-libs/ncurses`,
  `sys-libs/openssl`, `sys-libs/pam`, `sys-libs/popt`, `sys-libs/readline`, `sys-libs/sqlite`,
  `sys-libs/xz`, `sys-libs/zlib`, and `sys-libs/zstd`.

These are source recipes, not binary packages. The live ISO builds these
recipes directly into the live root filesystem with the x86-64 seed compiler;
it currently does not contain Xenz `.tar.zst` package archives.

## Native toolchain recipes

The final source recipes for the three toolchain components are now present:

- `sys-devel/binutils` 2.45.1 builds the assembler, linker, and binary tools
- `sys-libs/glibc` 2.44 builds the GNU C library and dynamic loader
- `sys-devel/gcc` 16.1.0 builds the C and C++ compiler, libgcc, and libstdc++

They use the configured compiler environment and install into `$DESTDIR`.
The glibc recipe adds `-O2` when the configured flags have no optimization
flag, installs the loader and C library under `/usr/lib` for the merged `/usr`
layout, and disables libcrypt because `sys-libs/libxcrypt` supplies it. The
GCC recipe uses the installed GMP, MPFR, MPC, and ISL libraries.

The ISO carries Buildroot's x86-64 glibc cross compiler as the temporary seed.
Its GCC and G++ wrappers are at
`/usr/libexec/xenz/bootstrap/host/bin/x86_64-buildroot-linux-gnu-gcc` and
`x86_64-buildroot-linux-gnu-g++`. Buildroot's host binutils and GCC executables
are rebuilt against the ISO's glibc sysroot. Both compilers were verified in a
generic `qemu64` VM by compiling and running test programs. The GCC recipe
cannot compile the first GCC without an existing compiler. Build the target
toolchain from Xenz recipes, then switch package builds to the target's native
compiler.

The stage-one bootstrap recipes are also present:

- `sys-devel/binutils-bootstrap` builds the assembler, linker, and binary tools
  with the seed compiler
- `sys-devel/gcc-bootstrap` builds a C-only stage-one compiler without target
  libc headers and with libgcc only

The Xenz package builder runs build and install steps on the host by default.
With `xenz pkg --install <package> --root=<path> --chroot`, the build and
install steps run inside a chroot of the target root with a private mount
namespace, so the target root's own compiler, libraries, and headers are used.
The sequence from a clean root is:

1. With the live seed compiler, install the base tools and `linux-headers`
   into the target root with host builds.
2. Install `sys-devel/binutils-bootstrap` and `sys-devel/gcc-bootstrap` into the
   target root. Both use package-specific toolchain overrides in the
   configuration when the default compiler is not the seed compiler.
3. Install `sys-libs/glibc` with `--chroot`. The stage-one compiler in the
   target root builds glibc against the target kernel headers.
4. Install `sys-devel/binutils` and `sys-devel/gcc` with `--chroot`. The
   final tools replace the bootstrap ones in the target root.

The dependency resolver orders the recipes, and `--chroot` gives isolated
sysroot builds. An automatic command that runs this whole bootstrap sequence
in one step is still missing. The final binutils, glibc, and GCC recipes do
not replace that bootstrap stage runner yet.

## Base commands and archive support

The `dev-vcs/git` recipe is present for `xenz sync` and source checkout.
The `sys-apps/tar`, `gzip`, `findutils`, `grep`, `sed`, `diffutils`, and
`which` recipes are also present. `sys-apps/tar` can use `sys-apps/zstd`
for zstd archives.

Declare `zstd` as both a runtime dependency of Xenz and an archive tool. Keep
the live ISO package cache format and Xenz archive reader on the same zstd
compression settings.

## Add for a bootable installed system

- `sys-apps/kmod` for kernel module loading

`sys-apps/openrc`, `sys-apps/dash`, and the core shell/library recipes already
exist. The OpenRC recipe builds with `sys-devel/meson`, installs
`/sbin/init -> openrc-init`, and starts getty services on `tty1` and `ttyS0`.
The live ISO boots through OpenRC to a login prompt in QEMU. The base set now
also contains `sys-apps/kbd`, `sys-apps/kmod`, and `sys-apps/procps` for the
keyboard, module, and sysctl boot services.

## Desktop-capable ISO

The live ISO includes the Wayland and X11 desktop stack: `gui-wm/sway`,
`gui-wm/hyprland`, `gui-terminals/foot`, `gui-apps/swaybg`, `gui-libs/wayland`,
`gui-libs/wlroots`, `media-libs/mesa`, `media-sound/pipewire`,
`media-sound/wireplumber`, `media-fonts/jetbrains-mono`, `x11-base/xorg-server`,
the X11 libraries, and `x11-drivers/xf86-input-libinput`. The Sway ricing set
includes `gui-apps/waybar`, `wofi`, `grim`, `slurp`, `wl-clipboard`, `mako`,
`swaylock`, `swayidle`, `wlogout`, `sys-power/brightnessctl`, and
`media-sound/playerctl`. Hyprland companions are `gui-apps/hyprlock`,
`hypridle`, and `hyprpicker`. Hardware tools `sys-apps/pciutils` and
`sys-apps/lm-sensors` are included. The Linux kernel enables storage, USB,
DRM graphics, sound, Ethernet, Wi-Fi, and Bluetooth drivers. Remaining work:
split graphics drivers into explicit `drivers/mesa`, `drivers/wayland-nvidia`,
and `drivers/x11-nvidia` packages as the specs require.

## Build order

Use this dependency order for the first usable base:

1. Build `binutils-bootstrap` and `gcc-bootstrap` with the ISO seed compiler;
   install Linux headers and build glibc with the stage-one compiler using
   `--chroot`. The bootstrap recipes and isolated build chroot exist; an
   automatic command for the full sequence is still missing.
2. Build the final `sys-devel/binutils` and `sys-devel/gcc`, then make, Meson,
   Ninja, CMake, and the Autotools support tools.
3. Build zlib, zstd, xz, bzip2, ncurses, readline, OpenSSL, libffi, libcap,
   libxcrypt, libyaml, and the remaining direct libraries.
4. Build coreutils, bash, dash, tar, Git, OpenRC, kmod, dracut, util-linux,
   eudev, networking tools, the kernel, firmware, and GRUB.
5. Build Xenz, sync the mainline index and recipes, then install and configure
   the base system on the manually mounted target root.

The current Xenz command builds and installs the existing recipes into a target
root with a staged `DESTDIR`, and the live ISO uses that path for its base
userland. The final toolchain recipes, the bootstrap stage recipes, and the
chroot build mode are present. An automatic command that runs the whole
bootstrap sequence and switches the configuration to the native compiler is
still missing.
