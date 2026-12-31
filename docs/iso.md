# Live ISO build

`scripts/build-iso.sh` checks the sibling repositories, builds a host `xenz`
under `build/xenz-util`, clones the pinned Buildroot release into
`buildroot-src`, applies the XenzmilOS external tree, and builds the ISO under
`buildroot-output`. It copies the final image to
`xenzmil-os-x86_64-mainline0.1.iso`. The image identifies itself as version
`0.1` of the `mainline` rolling channel. The version labels this
install-media snapshot; repository sync follows configured upstream branches
for updates, and recipes pin stable upstream releases.

The external package builds `xenz` from the sibling `xenz-util` checkout. The
rootfs post-build hook copies package recipes and patch overlays from
`xenz-pkg-repo`, creates an index with `xenzmil-index`, installs the
packagepatch Lua tool from the sibling `pakpatch` checkout, and installs the
x86-64 seed compiler under `/usr/libexec/xenz/bootstrap/host`.

The post-build hook runs `scripts/build-base-packages.sh`, which builds the
base recipes and the extra live packages from `xenz-pkg-repo` into
`buildroot-output/xenz-root` and copies that tree into the target root. The
build runs `xenz pkg --install` with the seed compiler from
`buildroot-output/host/bin`, rebuilt against the ISO glibc sysroot. Provided
markers under `var/db/xenz/provided` record the host build toolchain and
bootstrap tools for dependency resolution. The base set supplies the install
userland: Bash, coreutils, Dash, file, kbd, kmod, less, nano, Git, networking
tools, disk tools (util-linux, e2fsprogs, dosfstools, gptfdisk, parted), the
seed-compiler build tools (Perl, Python, make, Meson, Ninja, OpenRC, pkgconf,
procps, zstd), and the sys-libs library recipes they need. The extra set adds
the firmware tree for x86-64 hardware (`sys-kernel/linux-firmware`), the Wayland and X11
desktop stack (Wayland, wlroots, Sway, Foot, swaybg, Mesa, PipeWire,
WirePlumber, the font stack, Xorg server, X11 libraries, and the input driver),
CMake, and their supporting libraries;
Buildroot's Bash, coreutils, Dash, and Perl are disabled in the defconfig, and
`BR2_ROOTFS_MERGED_USR` makes `/bin`, `/sbin`, and `/lib` links into `/usr`. The Python recipe carries a patch for OpenSSL 4.
The build uses the real seed compiler binaries and a small target runner for
target binaries that must run during cross builds, such as the Python build.
The seed compiler rebuild key covers only the toolchain settings in the
defconfig, so package and image changes do not rebuild the compiler. Installed
packages have manifests under `var/db/xenz/installed`, and
`scripts/build-base-packages.sh` saves a build signature for each installed
recipe under `buildroot-output/xenz-recipe-state`. A later build rebuilds only
packages whose build recipe changed (`pkg_config.yml`, patches, or other recipe
files except `dependencies.yml`) and packages with a missing manifest;
dependency-only changes update the index without a package rebuild. Remove a
recipe signature or an installed manifest to force that package to rebuild.
`scripts/build-iso.sh` also hashes the ISO inputs (Buildroot settings, board
files, recipes, `xenz-util`, `pakpatch`, the index script, docs, and installed
manifests) and skips Buildroot and the ISO build when the saved
`buildroot-output/.xenz-iso-inputs` signature matches and the ISO exists.
Remove the stamp or change an input to rebuild the ISO.

OpenRC starts through the `/sbin/init` link to `openrc-init` installed by the
`sys-apps/openrc` recipe. The OpenRC overlay patch changes its agetty service
to run BusyBox `getty` with the `getty` argument order. The rootfs overlay
supplies `/etc/conf.d/agetty`, `/etc/conf.d/agetty.tty1`, and
`/etc/conf.d/agetty.ttyS0`, and the OpenRC recipe installs getty services for
`tty1` and `ttyS0` in the default runlevel. The overlay adds an OpenRC `udev` service in
`sysinit` and a `dhcpcd` service in `default`. The overlay also supplies the PAM `system-auth` and `login` files and
`/etc/securetty` so root can log in on the live consoles. The overlay
`/etc/issue` is the login banner. It tells the user to log in as `root` with
no password. The post-build hook copies the overlay after Buildroot writes its
default `/etc/issue`, so the banner stays in the image. See
[the setup guide](setup.md) for the first-boot steps.
The post-build hook removes the BusyBox init scripts, empties the Buildroot
inittab, and links `/usr/bin/sh` to the Dash recipe shell. The root login
shell is `/bin/bash`, so shell builtins such as `help` work at the console.
The kernel enables the DRM simple and Bochs framebuffers with the framebuffer
console, and the live GRUB entry requests a 1024x768 graphics mode. The video
console uses the framebuffer mode (1024x768 or larger, such as 1280x800 under
QEMU stdvga) instead of the 80x25 VGA text mode. The `sys-apps/kbd`
and `sys-apps/procps` recipes supply the console keymap and `sysctl --system`
commands used by the OpenRC boot services.

The GRUB live menu in `board/xenzmil/grub.cfg` has one generic entry that boots
the ISO kernel and initramfs on the video console and the `ttyS0` serial
console. Buildroot's GRUB ISO support emits BIOS and x86-64 UEFI boot records.

The ISO uses an Arch-style live layout:

- `/boot/vmlinuz-linux` and `/boot/initramfs-linux.img`
- `/boot/grub/grub.cfg` and `/boot/grub/grub-eltorito.img` for BIOS boot
- `/EFI/BOOT/BOOTx64.EFI` and `/EFI/BOOT/grub.cfg` for x86-64 UEFI boot
- `/x86_64/airootfs.sfs` for the live root squashfs (zstd, extreme)

An ext4 filesystem labeled `xenzmil-persist` on an attached disk is used as
the writable overlay, so live changes survive a reboot. The offline recipe
and index snapshot is kept in `/var/cache/xenz/pkgs`. The package manager
snapshot and commands are documented in the sibling `xenz-util` repository.

The ISO also contains:

- `/docs/README.md`, `/docs/quick-install.md`, `/docs/setup.md`, `/docs/iso.md`
- `/docs/xenz-util/README.md` and `/docs/xenz-util/` docs files

The live root also contains the same files in the standard doc folders:

- `/usr/share/doc/xenzmil/` for the OS docs
- `/usr/share/doc/xenz-util/` for the package manager docs

The post-build hook keeps the `/usr/lib/firmware` tree for x86-64 hardware in
the target root and leaves out firmware for non-x86 SoCs. LLVM is built in
`xenz-root` because Mesa needs it at build time. Its files, manifest, and
build environment snapshot are then removed from the live target root. The post-build hook also leaves the build tree (`/var/db/xenz/build`), package
manuals, translations, Python test files, example wallpapers, and LLVM headers,
tools, and static libraries out of the live root. The resulting ISO is about
1.2 GiB.

It leaves out syslinux, memtest86+, a second fallback kernel, a 32-bit UEFI
loader, a Gentoo portage tree, and LLVM binaries because XenzmilOS does not
need them on the install image.

The image is a Buildroot live environment with a merged `/usr`. BusyBox, Git,
tar, the C++ runtime, and the seed toolchain runtime still come from
Buildroot. Lua comes from the `dev-lang/lua` recipe. The package index and source recipes are present, but there
are no prebuilt binary package archives. The native binutils, glibc, and GCC
recipes and the `sys-devel/binutils-bootstrap` and `sys-devel/gcc-bootstrap`
recipes are present. The rootfs overlay installs `/etc/xenz/xenz.conf` and
`/etc/xenz/build/make.conf` for manual source installation. There is no disk
installer. Package manager usage is documented in the `xenz-util` repository.
Still missing: an automatic command for the full native bootstrap sequence and
alternative init switching.

Build prerequisites include the Buildroot host tools, CMake, GNU C and C++
compilers, Lua, Git, rsync, and the sibling `xenz-util`, `xenz-pkg-repo`,
`xenzmil-index`, and `pakpatch` checkouts. Set `JOBS` to override the parallel
build count.
