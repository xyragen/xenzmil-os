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
`/live/rootfs.squashfs`. A small static initramfs (`board/xenzmil/live-init.c`)
mounts the image read-only through a loop device, layers a tmpfs overlay over
it, and starts OpenRC in the merged root. This keeps the GRUB initrd small.

The image provides a live OpenRC system with a shell, `xenz`, package
metadata, packagepatch, and a base userland built from `xenz-pkg-repo` with
the target x86-64 seed compiler. The ALSA library, autoconf,
automake, Bash, bison, ca-certificates, cmake, coreutils, curl, Dash, dbus,
dhcpcd, dosfstools, dracut, e2fsprogs, eudev, file, flex, gawk, gettext, Git,
elogind, GLib, gmp, gptfdisk, GRUB, hwdata, iproute2, iputils, isl, kbd, kmod, less,
libdisplay-info, libdrm, libevdev, libinput, libnl,
libtool, libX11, libXau, libXcursor, libxcb, libXdmcp, libXext, libXfixes,
libXi, libXinerama, libXrandr, libXrender, libXtst, libfontenc, libpciaccess,
libxcvt, libxkbfile, libxshmfence, libXfont2, xkbcomp, xkeyboard-config, xtrans,
fontconfig, freetype, xorg-server, cairo, fribidi, gdk-pixbuf, harfbuzz, json-c,
libpng, pango, fcft, tllist, utf8proc, sway, swaybg, foot, JetBrains Mono,
xf86-input-libinput,
util-macros, xcb-proto, xorgproto,
Linux firmware, wireless regulatory database, Linux headers, Linux kernel,
libxkbcommon, LLVM, Lua,
m4,
make, Mesa, Meson,
mpc, mpfr, nano, Ninja, OpenRC, parted, patch, PCRE2, Perl, PipeWire, pixman, pkgconf,
popt,
procps,
Python,
seatd, shadow, texinfo, util-linux, wayland, wayland-protocols, WirePlumber,
wlroots, wpa_supplicant, xenz,
zstd, and library recipes replace the matching Buildroot packages, and the
target uses merged `/usr`. BusyBox, Lua, tar, and the C++ runtime still come
from Buildroot. `xenz sync` can advance the configured repository checkouts
along their upstream branches, and `xenz pkg --install` builds and installs
recipes into a target root. Isolated build chroots, binary package archives,
generation based GRUB entries, a graphical desktop, and the remaining
bootstrap recipes are still being implemented.

See [the setup guide](docs/setup.md) for how to boot and use the live image,
and [the bootstrap package checklist](docs/bootstrap-packages.md) for the
missing recipes needed for a first installed system and the intended build
order.
