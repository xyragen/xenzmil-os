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
`xenzmil-os-x86_64-mainline0.1.iso`. Its GRUB image contains both BIOS and x86-64 UEFI
boot entries. The image currently provides a live shell, `xenz`, package
metadata, packagepatch, and the listed userland tools. `xenz sync` can advance
the configured repository checkouts along their upstream branches, but Xenz
package installation and upgrades, isolated build chroots, generations, a
graphical desktop, and the custom OpenRC runtime are still being implemented.

See [the bootstrap package checklist](docs/bootstrap-packages.md) for the
missing recipes needed for a first installed system and the intended build
order.
