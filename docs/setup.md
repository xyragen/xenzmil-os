# Using the live image

This guide covers booting and using the XenzmilOS live image. To install
XenzmilOS on a disk, see [the installation guide](quick-install.md). To build
the live ISO, see [the live ISO build guide](iso.md).

XenzmilOS is the `mainline` rolling channel. Version `0.1` is the install-media
snapshot.

## Boot the live image

Attach the ISO to a virtual machine or a physical machine.

- Firmware: Legacy BIOS or x86-64 UEFI. The image has both boot records.
- Memory: at least 3 GiB. Use 4 GiB or more for comfortable disk installs.
- Disk: the live system does not need a disk. The live root runs from RAM
  unless you attach a persistence disk.

The GRUB menu has one entry, `XenzmilOS live`. After it boots, OpenRC starts
login prompts on the video console (`tty1`) and on the serial console (`ttyS0`,
115200 baud).

## Log in

The login banner shows the account and password:

```text
XenzmilOS mainline 0.1 (rolling)

Live session
  Log in as: root
  Password: none (press Enter)
```

Log in as `root` and press Enter when asked for a password. The root login
shell is `/bin/bash`.

Root can log in only on `tty1` through `tty6`, `ttyS0`, and `console`. These
consoles are listed in `/etc/securetty`.

## Network

The live boot starts the OpenRC `dhcpcd` service and requests a DHCP address on
each network interface. Check the address and route:

```sh
ip addr
ip route
```

If DHCP did not run, start the service manually:

```sh
rc-service dhcpcd start
ip addr
```

The live image includes `iproute2`, `iputils`, `wpa_supplicant`, and `libnl`.
The live image has no OpenRC service script for `wpa_supplicant`, so start it
by hand. Replace `wlan0`, `MyNetwork`, and `MyPassword` with your interface,
SSID, and password:

```sh
wpa_passphrase "MyNetwork" "MyPassword" > /etc/wpa_supplicant.conf
wpa_supplicant -B -i wlan0 -c /etc/wpa_supplicant.conf
dhcpcd wlan0
ip addr show wlan0
```

## Live persistence

By default the live root is a read-only squashfs image with a writable overlay
in RAM. Files written to the live system then exist only until reboot.

To keep changes across reboots, attach a disk and put an ext4 filesystem with
the label `xenzmil-persist` on a partition or whole disk:

```sh
lsblk
mkfs.ext4 -F -L xenzmil-persist /dev/vdb
```

Warning: formatting destroys data on the device. Choose the correct device for
your disk. On the next boot, the live boot code finds the filesystem labeled
`xenzmil-persist` and uses it as the writable overlay for `/`. If no such
filesystem exists, the live boot uses the RAM overlay again and changes are
lost on reboot.

Run `sync` before you reboot so disk data is flushed.

## Documentation in the live image

The live system has two separate doc folders:

- `/usr/share/doc/xenzmil/` holds the OS docs: `README.md`,
  `quick-install.md`, `setup.md`, and `iso.md`.
- `/usr/share/doc/xenz-util/` holds the package manager docs: `README.md`,
  `usage.md`, `cli.md`, `configuration.md`, and `package-index.md`.

The ISO also has these files under `/docs/` and `/docs/xenz-util/`.

## Live image contents

The live image includes a base shell and userland, disk and filesystem tools,
networking tools, the seed compiler, and a desktop stack. `docs/iso.md`
describes how the image is built, and `README.md` lists the included packages.

The live image does not include LLVM binaries. It includes the XenzmilOS kernel
and firmware for common x86-64 hardware. Firmware for non-x86 SoCs is left out.

## Installing software

The live image includes the `xenz` package manager and an offline recipe and
index snapshot in `/var/cache/xenz/pkgs`. Package manager usage, configuration,
and repository commands are documented in the sibling `xenz-util` repository:

These are installed in the live system under `/usr/share/doc/xenz-util/`:

- `/usr/share/doc/xenz-util/README.md`
- `/usr/share/doc/xenz-util/usage.md`
- `/usr/share/doc/xenz-util/cli.md`
- `/usr/share/doc/xenz-util/configuration.md`
- `/usr/share/doc/xenz-util/package-index.md`

The live configuration is `/etc/xenz/xenz.conf` with build settings in
`/etc/xenz/build/make.conf`. The live configuration points the compiler
settings at the seed compiler under `/usr/libexec/xenz/bootstrap/host/bin`, so
package builds work without extra setup. All binaries use the baseline x86-64
instruction set.

Because the live root is a RAM overlay by default, copy repositories you want
to keep under `/var/db/xenz` to persistent storage, or use an
`xenzmil-persist` disk.

## Install XenzmilOS on a disk

To install the base system on a disk, prepare partitions, mount the target at
`/mnt/xenzmil`, install packages from source, write `/etc/fstab`, build the
initramfs, and install GRUB. Follow [the installation guide](quick-install.md)
for the exact steps.
