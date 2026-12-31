#!/bin/sh
# Copyright (C) 2026 Xyragen
# Proprietary Software
# All Rights Reserved.
#
# Use of this software is permitted only as authorized
# under an applicable license agreement.
#
# Unauthorized copying, modification, or redistribution
# of the source code is prohibited.

set -eu

repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd -P)
workspace_root=$(dirname -- "$repo_root")
package_repo=$workspace_root/xenz-pkg-repo
index_repo=$workspace_root/xenzmil-index
packagepatch_root=$workspace_root/pakpatch
xenz_util_root=$workspace_root/xenz-util
buildroot_output=$repo_root/buildroot-output
build_root=$buildroot_output/xenz-root
recipe_state=$buildroot_output/xenz-recipe-state
package_closure=$repo_root/scripts/package-closure.lua
xenz_bin=$repo_root/build/xenz-util/xenz
# Use the real compiler binaries. Buildroot's wrapper rejects native /usr
# paths that libtool adds during staged installs, such as -L/usr/lib.
seed_cc=$buildroot_output/host/bin/x86_64-buildroot-linux-gnu-gcc.br_real
seed_cxx=$buildroot_output/host/bin/x86_64-buildroot-linux-gnu-g++.br_real
seed_ld=$buildroot_output/host/bin/x86_64-buildroot-linux-gnu-ld
config_file=$buildroot_output/xenz-build.conf
jobs=${JOBS:-$(getconf _NPROCESSORS_ONLN)}

for required_path in "$xenz_bin" "$seed_cc" "$seed_cxx" "$seed_ld" \
	"$xenz_util_root" "$index_repo/scripts/indexPackages.lua" \
	"$package_closure" "$packagepatch_root/bin/packagepatch"; do
	if [ ! -e "$required_path" ]; then
		echo "build-base-packages: required path not found: $required_path" >&2
		exit 1
	fi
done

mkdir -p "$build_root/var/db/xenz/pkgs" "$build_root/var/db/xenz/index" \
	"$build_root/var/db/xenz/provided"

# A recipe build signature covers the recipe files that change build output.
# Dependency metadata is left out because it does not change built files; the
# package index is regenerated on every run. xenz is also built from the
# moving xenz-util checkout, so its source tree is part of its signature.
recipe_build_signature() {
	package_dir=$1
	package_id=$2
	(
		cd "$package_dir" || exit 1
		find . -type f ! -name dependencies.yml -print0 |
			LC_ALL=C sort -z | xargs -0 -r sha256sum
		if [ "$package_id" = "sys-apps/xenz" ]; then
			cd "$xenz_util_root" || exit 1
			find . \( -path ./.git -o -path ./build -o -path ./.agent \) -prune -o \
				-type f -print0 | LC_ALL=C sort -z | xargs -0 -r sha256sum
		fi
	) | sha256sum | awk '{print $1}'
}

# First run without saved signatures: use file times to tell if a recipe
# changed after the package was installed.
recipe_newer_than_manifest() {
	package_dir=$1
	package_id=$2
	manifest=$3
	if [ -n "$(find "$package_dir" -type f ! -name dependencies.yml \
		-newer "$manifest" -print -quit)" ]; then
		return 0
	fi
	if [ "$package_id" = "sys-apps/xenz" ]; then
		if [ -n "$(find "$xenz_util_root" \
			\( -path "$xenz_util_root/.git" -o -path "$xenz_util_root/build" \
				-o -path "$xenz_util_root/.agent" \) -prune -o \
			-type f -newer "$manifest" -print -quit)" ]; then
			return 0
		fi
	fi
	return 1
}

for category in "$package_repo"/*; do
	[ -d "$category" ] || continue
	for package in "$category"/*; do
		[ -d "$package" ] || continue
		name=$(basename -- "$package")
		category_name=$(basename -- "$category")
		destination=$build_root/var/db/xenz/pkgs/$category_name/$name
		rm -rf "$destination"
		mkdir -p "$destination"
		cp -a "$package"/. "$destination"/
	done
done

lua "$index_repo/scripts/indexPackages.lua" "$package_repo" \
	"$build_root/var/db/xenz/index/index.yml" "$packagepatch_root"

cat > "$config_file" <<EOF
[system]
init = "openrc"
init_sh = "/bin/dash"
user_sh = "/bin/bash"
initramfs = "dracut"

[toolchain]
cc = "$seed_cc"
cxx = "$seed_cxx"
linker = "$seed_ld"
cflags = "-march=x86-64 -mtune=generic -I$build_root/usr/include"
cxxflags = "-march=x86-64 -mtune=generic -I$build_root/usr/include"
ldflags = "-L$build_root/usr/lib -Wl,-rpath-link,$build_root/usr/lib"
lto = false
jobs = $jobs

[flags]
global = ["-systemd"]
EOF

provided_packages="
dev-lang/perl
dev-lang/python
dev-vcs/git
net-misc/curl
sys-devel/autoconf
sys-devel/automake
sys-devel/binutils
sys-devel/bison
sys-devel/cmake
sys-devel/flex
sys-devel/gcc
sys-devel/gettext
sys-devel/gperf
sys-devel/libtool
sys-devel/m4
sys-devel/meson
sys-devel/ninja
sys-devel/patch
sys-devel/pkgconf
sys-devel/texinfo
sys-apps/bash
sys-libs/glibc
sys-libs/libstdc++
"

for package_id in $provided_packages; do
	category=${package_id%%/*}
	name=${package_id#*/}
	if [ ! -f "$build_root/var/db/xenz/installed/$category/$name" ]; then
		mkdir -p "$build_root/var/db/xenz/provided/$category"
		printf 'provided by the ISO build toolchain\n' \
			> "$build_root/var/db/xenz/provided/$category/$name"
	fi
done

target_sysroot=$buildroot_output/host/x86_64-buildroot-linux-gnu/sysroot
target_loader=$target_sysroot/lib/ld-linux-x86-64.so.2
target_run=$buildroot_output/xenz-target-run
cat > "$target_run" <<EOF
#!/bin/sh
library_path=\${LD_LIBRARY_PATH:+\$LD_LIBRARY_PATH:}$build_root/usr/lib:$target_sysroot/lib:$target_sysroot/usr/lib
if [ "\${1:-}" = --argv0 ]; then
	argv0=\${2:-}
	shift 2
else
	argv0=\${1:-}
fi
if [ \$# -eq 0 ]; then
	echo "usage: xenz-target-run [--argv0 NAME] PROGRAM [ARGS...]" >&2
	exit 2
fi
exec "$target_loader" --argv0 "\$argv0" --library-path "\$library_path" "\$@"
EOF
chmod +x "$target_run"

export XENZ_CONFIG=$config_file
export XENZ_TARGET_RUN=$target_run
export PKG_CONFIG_PATH=$build_root/usr/lib/pkgconfig:$build_root/usr/share/pkgconfig
export PKG_CONFIG_LIBDIR=$PKG_CONFIG_PATH
export PKG_CONFIG_SYSROOT_DIR=$build_root
export LD_LIBRARY_PATH=$build_root/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}
export PATH=$packagepatch_root/bin:$PATH

base_packages="
sys-libs/zlib
sys-libs/xz
sys-libs/zstd
sys-libs/bzip2
sys-libs/ncurses
sys-libs/readline
sys-libs/libffi
sys-libs/libuuid
sys-libs/libcap
sys-libs/gdbm
sys-libs/sqlite
sys-libs/attr
sys-libs/acl
sys-libs/libxcrypt
sys-libs/openssl
sys-libs/pam
sys-libs/libyaml
sys-libs/popt
sys-libs/tzdata
dev-libs/libnl
sys-devel/make
sys-devel/m4
sys-devel/autoconf
sys-devel/automake
sys-devel/flex
sys-devel/bison
sys-devel/patch
sys-devel/texinfo
sys-devel/libtool
sys-devel/gettext
sys-kernel/linux-headers
sys-kernel/linux
sys-kernel/wireless-regdb
sys-apps/dash
sys-apps/bash
sys-apps/coreutils
sys-apps/debianutils
sys-apps/gawk
sys-apps/zstd
sys-apps/file
sys-apps/less
sys-apps/kbd
sys-apps/kmod
sys-apps/dracut
sys-apps/procps
sys-apps/gzip
sys-apps/tar
sys-apps/grep
sys-apps/sed
sys-apps/diffutils
sys-apps/findutils
sys-apps/which
sys-apps/util-linux
sys-apps/nano
sys-apps/gptfdisk
sys-apps/parted
sys-apps/shadow
sys-apps/eudev
net-misc/curl
dev-vcs/git
sys-boot/grub
sys-apps/e2fsprogs
sys-apps/dosfstools
sys-apps/iproute2
sys-apps/dhcpcd
sys-apps/iputils
sys-apps/wpa_supplicant
sys-apps/ca-certificates
sys-apps/openrc
sys-apps/xenz
dev-lang/lua
dev-lang/python
dev-lang/perl
"

tool_packages="
sys-devel/meson
sys-devel/ninja
sys-devel/pkgconf
"

extra_packages="
sys-apps/sudo
sys-apps/psmisc
sys-apps/rsync
sys-apps/bash-completion
sys-apps/usbutils
net-misc/inetutils
net-misc/wget
app-admin/logrotate
app-admin/sysklogd
sys-process/cronie
sys-apps/pciutils
sys-apps/lm-sensors
sys-libs/expat
sys-libs/gmp
sys-libs/mpfr
sys-libs/mpc
sys-libs/isl
sys-libs/libdrm
sys-devel/cmake
sys-devel/llvm
sys-apps/dbus
sys-apps/elogind
sys-apps/hwdata
sys-apps/seatd
sys-kernel/linux-firmware
dev-libs/glib
dev-libs/json-c
dev-libs/libdisplay-info
dev-libs/libevdev
dev-libs/libinput
dev-libs/pcre2
dev-libs/tllist
dev-libs/utf8proc
gui-libs/wayland
gui-libs/wayland-protocols
gui-libs/wlroots
gui-apps/swaybg
gui-terminals/foot
gui-wm/sway
media-fonts/jetbrains-mono
media-libs/cairo
media-libs/fcft
media-libs/fontconfig
media-libs/freetype
media-libs/fribidi
media-libs/gdk-pixbuf
media-libs/harfbuzz
media-libs/libpng
dev-libs/libelf
dev-libs/spirv-headers
dev-libs/spirv-tools
dev-libs/spirv-llvm-translator
media-libs/mesa
media-libs/pango
media-sound/alsa-lib
media-sound/pipewire
media-sound/wireplumber
x11-proto/xorgproto
x11-proto/xcb-proto
x11-misc/util-macros
x11-misc/xkeyboard-config
x11-libs/xtrans
x11-libs/libXau
x11-libs/libXdmcp
x11-libs/libxcb
x11-libs/libX11
x11-libs/libXext
x11-libs/libXfixes
x11-libs/libXrender
x11-libs/libXrandr
x11-libs/libXcursor
x11-libs/libXi
x11-libs/libXinerama
x11-libs/libXtst
x11-libs/libxshmfence
x11-libs/libxkbcommon
x11-libs/libxkbfile
x11-libs/libxcvt
x11-libs/libfontenc
x11-libs/libpciaccess
x11-libs/pixman
x11-apps/xkbcomp
x11-drivers/xf86-input-libinput
x11-drivers/xf86-video-amdgpu
x11-drivers/xf86-video-intel
x11-drivers/xf86-video-nouveau
x11-drivers/xf86-video-vmware
x11-drivers/xf86-video-vesa
x11-drivers/xf86-video-fbdev
x11-drivers/xf86-video-vbox
x11-base/xorg-server
gui-apps/waybar
gui-apps/wofi
gui-apps/grim
gui-apps/slurp
gui-apps/wl-clipboard
gui-apps/mako
gui-apps/swaylock
gui-apps/swayidle
gui-apps/wlogout
sys-power/brightnessctl
media-sound/playerctl
gui-wm/hyprland
gui-apps/hyprlock
gui-apps/hypridle
gui-apps/hyprpicker
app-admin/ccache
app-admin/doas
app-admin/eselect
dev-libs/glibmm
dev-libs/libevent
dev-libs/libmnl
dev-libs/libnftnl
dev-libs/libpipeline
dev-libs/libuv
dev-libs/spdlog
net-dns/bind-tools
net-firewall/nftables
net-misc/bridge-utils
net-misc/ethtool
net-misc/iperf3
net-misc/openssh
net-wireless/iw
net-wireless/rfkill
sys-apps/acpid
sys-apps/chrony
sys-apps/dmidecode
sys-apps/lshw
sys-apps/man-db
sys-apps/man-pages
sys-apps/screen
sys-apps/smartmontools
sys-apps/tmux
sys-fs/btrfs-progs
sys-fs/cryptsetup
sys-fs/lvm2
sys-fs/mdadm
sys-fs/squashfs-tools
sys-fs/xfsprogs
sys-process/htop
sys-process/iotop
sys-process/lsof
sys-process/strace
sys-process/sysstat
"

# Rebuild only packages whose recipe changed since the last install, and
# restore packages whose manifest is missing. The expected set is the
# dependency closure of the live package lists. Remove old packaged files
# through xenz so stale files do not remain in xenz-root.
expected_packages=$(lua "$package_closure" \
	"$build_root/var/db/xenz/index/index.yml" "$packagepatch_root" \
	$tool_packages $base_packages $extra_packages)
changed_packages=""
missing_packages=""
for package_id in $expected_packages; do
	category=${package_id%%/*}
	package_name=${package_id#*/}
	package=$package_repo/$category/$package_name
	if [ ! -d "$package" ]; then
		echo "build-base-packages: recipe not found for $package_id" >&2
		exit 1
	fi
	manifest=$build_root/var/db/xenz/installed/$package_id
	provided=$build_root/var/db/xenz/provided/$package_id
	if [ ! -f "$manifest" ]; then
		if [ ! -f "$provided" ]; then
			missing_packages="$missing_packages $package_id"
		fi
		continue
	fi
	state_file=$recipe_state/$package_id
	signature=$(recipe_build_signature "$package" "$package_id")
	rebuild=no
	if [ -f "$state_file" ]; then
		old_signature=$(cat "$state_file")
		if [ "$old_signature" != "$signature" ]; then
			rebuild=yes
		fi
	elif recipe_newer_than_manifest "$package" "$package_id" "$manifest"; then
		rebuild=yes
	fi
	if [ "$rebuild" = yes ]; then
		echo "Rebuilding $package_id: recipe changed"
		"$xenz_bin" pkg --remove "$package_id" --root="$build_root" >/dev/null
		changed_packages="$changed_packages $package_id"
	fi
done

for package_id in $tool_packages; do
	"$xenz_bin" pkg --install "$package_id" --root="$build_root"
done

for package_id in $base_packages; do
	"$xenz_bin" pkg --install "$package_id" --root="$build_root"
done

for package_id in $extra_packages; do
	"$xenz_bin" pkg --install "$package_id" --root="$build_root"
done

# Restore changed or missing packages that are not in the live package lists.
for package_id in $changed_packages $missing_packages; do
	if [ ! -f "$build_root/var/db/xenz/installed/$package_id" ] &&
		[ ! -f "$build_root/var/db/xenz/provided/$package_id" ]; then
		"$xenz_bin" pkg --install "$package_id" --root="$build_root"
	fi
done

# Save the signature of each installed package's recipe for the next build.
for category in "$package_repo"/*; do
	[ -d "$category" ] || continue
	category_name=$(basename -- "$category")
	for package in "$category"/*; do
		[ -d "$package" ] || continue
		package_name=$(basename -- "$package")
		package_id=$category_name/$package_name
		[ -f "$build_root/var/db/xenz/installed/$package_id" ] || continue
		mkdir -p "$recipe_state/$category_name"
		recipe_build_signature "$package" "$package_id" > "$recipe_state/$package_id"
	done
done

echo "Base system packages installed into $build_root"
