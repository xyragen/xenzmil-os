# Setup

This guide describes how to start and use the XenzmilOS live image. XenzmilOS
is the `mainline` rolling channel. Version `0.1` is the install-media snapshot.

## 1. Build the ISO

Follow [the live ISO build guide](iso.md). The build creates
`xenzmil-os-x86_64-mainline0.1.iso` in the repository root.

## 2. Boot the live image

Attach the ISO to a virtual machine or a physical machine.

- Firmware: BIOS or x86-64 UEFI. The image carries both boot records.
- Memory: at least 3 GB. Use 4 GB for comfort.
- Disk: the live image does not need a disk. Everything runs from RAM.

The GRUB menu has one entry: `XenzmilOS live`. After it boots, OpenRC starts
two login prompts: `tty1` on the video console and `ttyS0` on the serial
console at 115200 baud.

## 3. Log in

The login banner shows the account to use:

```
XenzmilOS mainline 0.1 (rolling)

Live session
  Log in as: root
  Password: none (press Enter)
```

Type `root` and press Enter. The account has no password, so press Enter at the
password prompt. The shell is `/bin/bash`.

## 4. Network

The live boot starts the OpenRC `dhcpcd` service and asks DHCP for an address
on every network interface. Check the address with:

```sh
ip addr
```

If DHCP did not run, start the service manually:

```sh
rc-service dhcpcd start
```

## 5. Sync the repositories

The live configuration is `/etc/xenz/xenz.conf` and
`/etc/xenz/build/make.conf`. `xenz.conf` points `xenz` at the mainline index
and package repositories. `make.conf` sets the compiler, flags, jobs, and
`USE` flags. If a target root lacks these files, `xenz` creates them with
defaults on first use. The ISO ships an offline recipe and index snapshot in
`/var/cache/xenz/pkgs`; `xenz pkg` uses it until the first sync. Copy repositories you want to keep under `/var/db/xenz` to your disk
first, because `/` is a RAM overlay unless you boot with an
`xenzmil-persist` disk. To clone or update them from upstream:

```sh
xenz sync
```

`xenz sync` clones missing repositories into `/var/db/xenz/index` and
`/var/db/xenz/pkgs`, then uses `git pull --ff-only` on existing clones. It
stops when a checkout has local changes.

## 6. Work with packages

The live image has a shell, coreutils, `nano`, Git, networking, and the
compiler tools to run `xenz pkg --install`. For disk work it includes `sgdisk`,
`gdisk`, `cgdisk`, `parted`, `cfdisk`, `fdisk`, `mkfs.ext4`, and `mkfs.vfat`.
It includes Linux firmware for common x86-64 hardware and a desktop stack: Sway, Hyprland,
Foot, swaybg, Wayland, wlroots, Mesa, PipeWire, WirePlumber, fonts, Xorg server,
and the X11 libraries. Sway ricing tools are included: Waybar, wofi, grim,
slurp, wl-clipboard, mako, swaylock, swayidle, wlogout, brightnessctl, and
playerctl. Hyprland tuning tools hyprlock, hypridle, and hyprpicker are also
included, along with pciutils (`lspci` / `setpci`) and lm-sensors. It does not
include LLVM binaries; LLVM is in the recipe
index and `xenz` can build it when a package needs it. The live configuration
points the compiler settings at the seed compiler under
`/usr/libexec/xenz/bootstrap/host/bin`, so a package build works without
extra setup. All binaries use the baseline x86-64 instruction set.

Search the index:

```sh
xenz pkg --search <query>
```

Install or remove a package:

```sh
xenz pkg --install <category/package>
xenz pkg --remove <category/package>
```

`--root=<path>` selects another target root, for example a mounted disk:

```sh
xenz pkg --install sys-apps/less --root=/mnt/xenzmil
```

Install reads `var/db/xenz/index/index.yml` under the target root when it
exists, otherwise the configured offline index under
`/var/cache/xenz/pkgs`. It builds each recipe from source with the seed
compiler and records a manifest under `var/db/xenz/installed`. The live image
does not contain binary package archives. Each package is compiled from
source, so installs can take time.

The native toolchain recipes and the `sys-devel/binutils-bootstrap` and
`sys-devel/gcc-bootstrap` recipes are present. Add `--chroot` to
`xenz pkg --install` or `xenz config --rebuild` to run build and install steps
inside a chroot of the target root, so the target root's own compiler and
libraries are used. An automatic command that runs the whole native bootstrap
sequence is not ready yet. The xenz-pkg-repo README lists the native toolchain
recipes and their build conditions.

XenzmilOS has no disk installer. You partition and mount a disk by hand,
write `/etc/xenz/xenz.conf` and `/etc/xenz/build/make.conf`, install packages
from source, and write the boot files. See
[the manual install guide](quick-install.md) for the full steps.

The standard boot filesystem layout is `/boot/vmlinuz-linux`,
`/boot/initramfs-linux.img`, `/boot/grub/grub.cfg`, and the EFI system
partition mounted at `/boot/efi`.

## 7. Persist changes

The live root uses a tmpfs overlay over the read-only squashfs image by
default. Files written to `/` then exist only until reboot. To keep files
across reboots, attach a disk and make an ext4 partition or filesystem with
the label `xenzmil-persist`:

```sh
mkfs.ext4 -L xenzmil-persist /dev/vdb
```

The live boot finds that label and uses it as the writable overlay for `/`.
The next boot with the same disk keeps files from the previous session. If no
`xenzmil-persist` filesystem exists, the live boot falls back to a RAM overlay
and changes are lost on reboot. Run `sync` before you reboot so disk data is
flushed.

## Notes

- The live image includes firmware for x86-64 hardware from
  `sys-kernel/linux-firmware`. Firmware for non-x86 SoCs and build-only
  files stay out of the image.
- Root can log in only on `tty1` through `tty6`, `ttyS0`, and `console`; these
  are listed in `/etc/securetty`.
