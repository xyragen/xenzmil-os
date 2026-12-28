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

target_dir=${1:?Buildroot target directory is required}
script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
repo_root=$(CDPATH= cd -- "$script_dir/../.." && pwd -P)
workspace_root=$(dirname -- "$repo_root")
package_repo=$workspace_root/xenz-pkg-repo
index_repo=$workspace_root/xenzmil-index
packagepatch_root=$workspace_root/pakpatch
cache_dir=$target_dir/var/cache/xenz/pkgs
db_index_dir=$target_dir/var/db/xenz/index

for required_path in "$package_repo" "$index_repo/scripts/indexPackages.lua" \
	"$packagepatch_root/bin/packagepatch" "$packagepatch_root/src"; do
	if [ ! -e "$required_path" ]; then
		echo "xenzmil post-build: required path not found: $required_path" >&2
		exit 1
	fi
done

mkdir -p "$cache_dir" "$db_index_dir" "$target_dir/usr/libexec/packagepatch"
for category in "$package_repo"/*; do
	[ -d "$category" ] || continue
	cp -a "$category" "$cache_dir/"
done
cp -a "$packagepatch_root/bin" "$packagepatch_root/src" \
	"$target_dir/usr/libexec/packagepatch/"

lua "$index_repo/scripts/indexPackages.lua" "$package_repo" \
	"$cache_dir/index.yml" "$packagepatch_root"
cp "$cache_dir/index.yml" "$db_index_dir/index.yml"
