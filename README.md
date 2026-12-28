# XenzmilOS

This repository owns the Buildroot based live image, kernel configuration,
boot menu, and root filesystem overlay. The unified `xenz` command is built
from the sibling `xenz-util` repository through this external Buildroot tree.

Build the x86-64 ISO with:

```sh
./scripts/build-iso.sh
```

The build uses the pinned Buildroot 2026.11 commit and creates
`xenzmil-live-x86_64.iso`. Its GRUB image contains both BIOS and x86-64 UEFI
boot entries. The image currently provides a live shell, `xenz`, package
metadata, packagepatch, and the listed userland tools. Full Xenz installation,
source build chroots, generations, a graphical desktop, and the custom OpenRC
runtime are still being implemented.
