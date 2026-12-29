# Live ISO build

`scripts/build-iso.sh` checks the sibling repositories, clones the pinned
Buildroot release into `buildroot-src`, applies the XenzmilOS external tree,
and builds the ISO under `buildroot-output`. It copies the final image to
`xenzmil-os-x86_64-mainline0.1.iso`. The image identifies itself as version `0.1` of
the `mainline` rolling, unstable channel. The version labels this install-media
snapshot; repository sync follows configured upstream branches for updates.

The external package builds `xenz` from the sibling `xenz-util` checkout. The
rootfs post-build hook copies package recipes and patch overlays from
`xenz-pkg-repo`, creates an index with `xenzmil-index`, and installs the
packagepatch Lua tool from the sibling `pakpatch` checkout. Buildroot's GRUB
ISO support emits BIOS and x86-64 UEFI boot records.

The image carries a temporary x86-64 glibc cross compiler under
`/usr/libexec/xenz/bootstrap/host`. Buildroot's host binutils and GCC programs
are rebuilt against the ISO's glibc sysroot so they run on the x86-64 baseline
instead of inheriting the build host's CPU requirement. A BIOS QEMU run using
the generic `qemu64` CPU booted to a shell; the seed GCC and G++ each compiled
and ran a test program there. The seed is temporary: the native installed
toolchain is intended to come from the Xenz package recipes.

The current root filesystem is a Buildroot live environment. The package
index and source recipes are present, but there are no prebuilt Xenz binary
archives. Xenz package installation and isolated source builds are not yet
implemented, so repository sync exists but the complete rolling package
upgrade path and self-hosting installer are not ready yet.

Build prerequisites include the Buildroot host tools, GNU C and C++ compilers,
Lua, Git, and the sibling `xenz-util`, `xenz-pkg-repo`, `xenzmil-index`, and
`pakpatch` checkouts. Set `JOBS` to override the parallel build count.
