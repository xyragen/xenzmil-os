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
buildroot_source=$repo_root/buildroot-src
buildroot_output=$repo_root/buildroot-output
buildroot_commit=fdd5941e9753447802dc5fdcd67da3fc31f86659
buildroot_url=https://gitlab.com/buildroot.org/buildroot.git
external_link=$buildroot_source/board/xenzmil
iso_name=xenzmil-os-x86_64-mainline0.1.iso

need_command() {
	if ! command -v "$1" >/dev/null 2>&1; then
		echo "build-iso: required command not found: $1" >&2
		exit 1
	fi
}

for command_name in git make cmake gcc g++ patch bc perl python3 rsync cpio unzip file \
	find sed awk tar gzip bzip2 xz lua getconf wget which diff cmp; do
	need_command "$command_name"
done

for sibling in xenz-util xenz-pkg-repo xenzmil-index pakpatch; do
	if [ ! -d "$workspace_root/$sibling" ]; then
		echo "build-iso: sibling repository is missing: $workspace_root/$sibling" >&2
		exit 1
	fi
done

cmake -S "$workspace_root/xenz-util" -B "$repo_root/build/xenz-util" \
	-DBUILD_TESTING=OFF >/dev/null
cmake --build "$repo_root/build/xenz-util" \
	-j"${JOBS:-$(getconf _NPROCESSORS_ONLN)}" >/dev/null

if [ ! -d "$buildroot_source/.git" ]; then
	if [ -e "$buildroot_source" ]; then
		echo "build-iso: buildroot-src exists but is not a Git checkout" >&2
		exit 1
	fi
	git clone --depth 1 --branch 2026.11 "$buildroot_url" "$buildroot_source"
fi

actual_commit=$(git -C "$buildroot_source" rev-parse HEAD)
if [ "$actual_commit" != "$buildroot_commit" ]; then
	echo "build-iso: expected Buildroot $buildroot_commit, found $actual_commit" >&2
	exit 1
fi

if [ -L "$external_link" ]; then
	if [ "$(readlink "$external_link")" != "$repo_root/board/xenzmil" ]; then
		echo "build-iso: Buildroot board/xenzmil link points elsewhere" >&2
		exit 1
	fi
elif [ -e "$external_link" ]; then
	echo "build-iso: Buildroot already has a board/xenzmil path" >&2
	exit 1
else
	ln -s "$repo_root/board/xenzmil" "$external_link"
fi

if [ ! -e "$buildroot_source/board/xenzmil/grub-efi.cfg" ]; then
	mkdir -p "$buildroot_source/board/xenzmil"
	cp "$repo_root/board/xenzmil/grub-efi.cfg" \
		"$buildroot_source/board/xenzmil/grub-efi.cfg"
fi

make -C "$buildroot_source" O="$buildroot_output" BR2_EXTERNAL="$repo_root" \
	CFLAGS_FOR_BUILD="-O2 -march=x86-64 -mtune=generic" \
	CXXFLAGS_FOR_BUILD="-O2 -march=x86-64 -mtune=generic" \
	HOST_CFLAGS="-O2 -march=x86-64 -mtune=generic -I$buildroot_output/host/include" \
	HOST_CXXFLAGS="-O2 -march=x86-64 -mtune=generic -I$buildroot_output/host/include" \
	xenzmil_x86_64_defconfig
make -C "$buildroot_source" O="$buildroot_output" BR2_EXTERNAL="$repo_root" \
	CFLAGS_FOR_BUILD="-O2 -march=x86-64 -mtune=generic" \
	CXXFLAGS_FOR_BUILD="-O2 -march=x86-64 -mtune=generic" \
	HOST_CFLAGS="-O2 -march=x86-64 -mtune=generic -I$buildroot_output/host/include" \
	HOST_CXXFLAGS="-O2 -march=x86-64 -mtune=generic -I$buildroot_output/host/include" \
	-j"${JOBS:-$(getconf _NPROCESSORS_ONLN)}"

bootstrap_cc=$buildroot_output/host/bin/x86_64-buildroot-linux-gnu-gcc
bootstrap_cxx=$buildroot_output/host/bin/x86_64-buildroot-linux-gnu-g++
bootstrap_stamp=$buildroot_output/host/.xenz-glibc-bootstrap-compiler
# Only toolchain settings affect the seed compiler built against the glibc
# sysroot. Package and image options must not force a compiler rebuild.
bootstrap_config_hash=$(sed -n \
	-e '/^BR2_x86_64=/p' \
	-e '/^BR2_TOOLCHAIN/p' \
	-e '/^BR2_PACKAGE_HOST_LINUX_HEADERS/p' \
	-e '/^BR2_INSTALL_LIBSTDCPP/p' \
	"$repo_root/configs/xenzmil_x86_64_defconfig" | sha256sum | awk '{print $1}')
bootstrap_signature=$buildroot_commit:$bootstrap_config_hash:glibc-host-compiler-v2
old_bootstrap_signature=
if [ -f "$bootstrap_stamp" ]; then
	old_bootstrap_signature=$(cat "$bootstrap_stamp")
fi

if [ "$old_bootstrap_signature" != "$bootstrap_signature" ]; then
	make -C "$buildroot_source" O="$buildroot_output" \
		HOSTCC=/usr/bin/gcc HOSTCXX=/usr/bin/g++ \
		host-binutils-dirclean host-gcc-final-dirclean
	make -C "$buildroot_source" O="$buildroot_output" \
		CFLAGS_FOR_BUILD="-O2 -march=x86-64 -mtune=generic" \
		CXXFLAGS_FOR_BUILD="-O2 -march=x86-64 -mtune=generic" \
		HOSTCC="$bootstrap_cc" HOSTCXX="$bootstrap_cxx" \
		HOST_CFLAGS="-O2 -march=x86-64 -mtune=generic -I$buildroot_output/host/include" \
		HOST_CXXFLAGS="-O2 -march=x86-64 -mtune=generic -I$buildroot_output/host/include" \
		-j"${JOBS:-$(getconf _NPROCESSORS_ONLN)}" host-binutils
	make -C "$buildroot_source" O="$buildroot_output" \
		CFLAGS_FOR_BUILD="-O2 -march=x86-64 -mtune=generic" \
		CXXFLAGS_FOR_BUILD="-O2 -march=x86-64 -mtune=generic" \
		HOSTCC="$bootstrap_cc" HOSTCXX="$bootstrap_cxx" \
		HOST_CFLAGS="-O2 -march=x86-64 -mtune=generic -I$buildroot_output/host/include" \
		HOST_CXXFLAGS="-O2 -march=x86-64 -mtune=generic -I$buildroot_output/host/include" \
		-j"${JOBS:-$(getconf _NPROCESSORS_ONLN)}" host-gcc-final
	printf '%s\n' "$bootstrap_signature" > "$bootstrap_stamp"
	make -C "$buildroot_source" O="$buildroot_output" BR2_EXTERNAL="$repo_root" \
		CFLAGS_FOR_BUILD="-O2 -march=x86-64 -mtune=generic" \
		CXXFLAGS_FOR_BUILD="-O2 -march=x86-64 -mtune=generic" \
		HOST_CFLAGS="-O2 -march=x86-64 -mtune=generic -I$buildroot_output/host/include" \
		HOST_CXXFLAGS="-O2 -march=x86-64 -mtune=generic -I$buildroot_output/host/include" \
		-j"${JOBS:-$(getconf _NPROCESSORS_ONLN)}"
fi

iso_path=$buildroot_output/images/rootfs.iso9660
if [ ! -s "$iso_path" ]; then
	echo "build-iso: Buildroot did not produce $iso_path" >&2
	exit 1
fi

cp "$iso_path" "$repo_root/$iso_name"
echo "Created $repo_root/$iso_name"
