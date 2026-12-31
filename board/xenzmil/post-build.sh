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
xenz_util_root=$workspace_root/xenz-util
buildroot_host=$(CDPATH= cd -- "$target_dir/../host" && pwd -P)
build_root=$(CDPATH= cd -- "$target_dir/../xenz-root" 2>/dev/null && pwd -P || true)
cache_dir=$target_dir/var/cache/xenz/pkgs
bootstrap_host=$target_dir/usr/libexec/xenz/bootstrap/host

for required_path in "$package_repo" "$index_repo/scripts/indexPackages.lua" \
	"$packagepatch_root/bin/packagepatch" "$packagepatch_root/src" \
	"$xenz_util_root/README.md" "$repo_root/scripts/build-base-packages.sh"; do
	if [ ! -e "$required_path" ]; then
		echo "xenzmil post-build: required path not found: $required_path" >&2
		exit 1
	fi
done

# Remove files from the previous xenz package set, so packages removed from
# the live list do not stay in the image.
if [ -d "$target_dir/var/db/xenz/installed" ]; then
	find "$target_dir/var/db/xenz/installed" -type f -print0 | \
		xargs -0 cat | while IFS= read -r path; do
			[ -n "$path" ] || continue
			rm -f "$target_dir/$path"
			dir=$(dirname -- "$path")
			while [ "$dir" != "." ] && [ "$dir" != "/" ]; do
				rmdir "$target_dir/$dir" 2>/dev/null || break
				dir=$(dirname -- "$dir")
			done
		done
fi
rm -rf "$target_dir/var/db/xenz/installed" "$target_dir/var/db/xenz/build" \
	"$target_dir/var/db/xenz/pkgs" "$target_dir/var/db/xenz/index" \
	"$target_dir/var/db/xenz/provided" "$target_dir/var/cache/xenz/pkgs" \
	"$target_dir/tmp/xenz"
find "$target_dir/usr" "$target_dir/etc" -depth -type d -empty -delete 2>/dev/null || true

mkdir -p "$cache_dir" "$target_dir/usr/libexec/packagepatch"
for category in "$package_repo"/*; do
	[ -d "$category" ] || continue
	cp -a "$category" "$cache_dir/"
done
cp -a "$packagepatch_root/bin" "$packagepatch_root/src" \
	"$target_dir/usr/libexec/packagepatch/"

rm -rf "$bootstrap_host"
mkdir -p "$bootstrap_host/bin" "$bootstrap_host/lib/gcc" "$bootstrap_host/libexec/gcc"
cp -a "$buildroot_host/bin/toolchain-wrapper" \
	"$buildroot_host"/bin/x86_64-buildroot-linux-gnu-* "$bootstrap_host/bin/"
cp -a "$buildroot_host/lib/gcc/x86_64-buildroot-linux-gnu" "$bootstrap_host/lib/gcc/"
cp -a "$buildroot_host/libexec/gcc/x86_64-buildroot-linux-gnu" \
	"$bootstrap_host/libexec/gcc/"
cp -a "$buildroot_host/x86_64-buildroot-linux-gnu" "$bootstrap_host/"
for library in gmp mpc mpfr z; do
	for file in "$buildroot_host/lib/lib$library.so"*; do
		[ -e "$file" ] || continue
		cp -a "$file" "$bootstrap_host/lib/"
	done
done

lua "$index_repo/scripts/indexPackages.lua" "$package_repo" \
	"$cache_dir/index.yml" "$packagepatch_root"

"$repo_root/scripts/build-base-packages.sh"
build_root=$(CDPATH= cd -- "$target_dir/../xenz-root" && pwd -P)

rsync -aH --exclude=/bin --exclude=/sbin --exclude=/lib --exclude=/lib64 \
	--exclude=/var/db/xenz/build \
	"$build_root/" "$target_dir/"
# The build root carries recipe and index snapshots for the build. Keep the
# live image free of them under /var/db/xenz so `xenz sync` can clone the
# repositories into that path. The offline snapshot stays in /var/cache/xenz.
rm -rf "$target_dir/var/db/xenz/pkgs" "$target_dir/var/db/xenz/index"
# Build environment snapshots were recorded with build-host toolchain paths.
# Rewrite them to the live paths and job count so `xenz config --rebuild`
# does not rebuild every installed package on an unchanged live system.
if [ -d "$target_dir/var/db/xenz/build-env" ]; then
	find "$target_dir/var/db/xenz/build-env" -type f -exec sed -i \
		-e "s#$buildroot_host/bin/x86_64-buildroot-linux-gnu-#/usr/libexec/xenz/bootstrap/host/bin/x86_64-buildroot-linux-gnu-#g" \
		-e "s#$build_root/usr#/usr#g" \
		-e 's/^MAKEFLAGS=-j.*/MAKEFLAGS=-j2/' {} +
fi
# The build root also carries /etc files, so apply the board overlay again
# after the rsync to keep the live image configuration.
cp -a "$repo_root/board/xenzmil/rootfs-overlay/." "$target_dir/"
# Remove files from older images, such as the removed disk installer and the
# old single-file configuration path.
rm -f "$target_dir/usr/bin/xenz-install" \
	"$target_dir/etc/xenzmil/xenzmil.conf"
rmdir "$target_dir/etc/xenzmil" 2>/dev/null || true
# Keep the full firmware tree in the live image so common hardware works out
# of the box. The regulatory database is part of it.
for regulatory_file in regulatory.db regulatory.db.p7s; do
	if [ ! -e "$target_dir/usr/lib/firmware/$regulatory_file" ]; then
		echo "xenzmil post-build: missing $regulatory_file in target" >&2
		exit 1
	fi
done
# The live image builds with the bootstrap compiler. LLVM is needed to build
# Mesa during the image build, but its development binaries and static
# libraries are too large for the install image. Remove it from the live root
# while keeping the recipe and its installed build data in xenz-root.
llvm_manifest=$target_dir/var/db/xenz/installed/sys-devel/llvm
if [ -s "$llvm_manifest" ]; then
	while IFS= read -r path; do
		[ -n "$path" ] || continue
		rm -f "$target_dir/$path"
	done < "$llvm_manifest"
fi
# Remove LLVM files even when the installed manifest was incomplete, so the
# live image never carries the build-only LLVM toolchain.
rm -rf "$target_dir/usr/include/llvm" "$target_dir/usr/include/llvm-c" \
	"$target_dir/usr/include/clang" "$target_dir/usr/include/clang-c" \
	"$target_dir/usr/include/lld" "$target_dir/usr/lib/clang" \
	"$target_dir/usr/lib/cmake/llvm" "$target_dir/usr/lib/cmake/clang" \
	"$target_dir/usr/lib/cmake/lld" "$target_dir/usr/lib/libscanbuild" \
	"$target_dir/usr/lib/libear" "$target_dir/usr/share/clang" \
	"$target_dir/usr/share/scan-build" "$target_dir/usr/share/scan-view" \
	"$target_dir/usr/share/opt-viewer"
rm -f "$target_dir"/usr/lib/libLLVM* "$target_dir"/usr/lib/libclang* \
	"$target_dir"/usr/lib/libLTO* "$target_dir"/usr/lib/liblld* \
	"$target_dir"/usr/lib/libRemarks*
for llvm_path in "$target_dir"/usr/bin/clang "$target_dir"/usr/bin/clang++ \
	"$target_dir"/usr/bin/clang-* "$target_dir"/usr/bin/llvm-* \
	"$target_dir"/usr/bin/opt "$target_dir"/usr/bin/llc \
	"$target_dir"/usr/bin/lli "$target_dir"/usr/bin/lld \
	"$target_dir"/usr/bin/lld-link "$target_dir"/usr/bin/ld.lld \
	"$target_dir"/usr/bin/ld64.lld "$target_dir"/usr/bin/wasm-ld \
	"$target_dir"/usr/bin/dsymutil "$target_dir"/usr/bin/sancov \
	"$target_dir"/usr/bin/sanstats "$target_dir"/usr/bin/scan-build \
	"$target_dir"/usr/bin/scan-build-py "$target_dir"/usr/bin/scan-view \
	"$target_dir"/usr/bin/git-clang-format "$target_dir"/usr/bin/hmaptool \
	"$target_dir"/usr/bin/diagtool "$target_dir"/usr/bin/analyze-build \
	"$target_dir"/usr/bin/intercept-build "$target_dir"/usr/bin/offload-arch \
	"$target_dir"/usr/bin/amdgpu-arch "$target_dir"/usr/bin/nvptx-arch \
	"$target_dir"/usr/bin/llubi "$target_dir"/usr/bin/reduce-chunk-list \
	"$target_dir"/usr/bin/verify-uselistorder \
	"$target_dir"/usr/libexec/ccc-analyzer \
	"$target_dir"/usr/libexec/c++-analyzer \
	"$target_dir"/usr/libexec/analyze-c++ \
	"$target_dir"/usr/libexec/analyze-cc \
	"$target_dir"/usr/libexec/intercept-c++ \
	"$target_dir"/usr/libexec/intercept-cc \
	"$target_dir"/usr/share/man/man1/scan-build.1; do
	[ -e "$llvm_path" ] || [ -L "$llvm_path" ] || continue
	case "${llvm_path##*/}" in
		llvm-spirv) continue ;;
	esac
	rm -f "$llvm_path"
done
rm -f "$llvm_manifest" \
	"$target_dir/var/db/xenz/build-env/sys-devel/llvm"
find "$target_dir/usr" -depth -type d -empty -delete 2>/dev/null || true
if find "$target_dir/usr/bin" -maxdepth 1 \( -name 'clang*' -o -name 'llvm-*' \) \
	! -name 'llvm-spirv' | grep -q . || [ -d "$target_dir/usr/lib/clang" ] ||
	[ -d "$target_dir/usr/include/llvm" ] || [ -d "$target_dir/usr/include/clang" ]; then
	echo "xenzmil post-build: LLVM files remain in the live image" >&2
	exit 1
fi
# Keep only files the live x86-64 system needs at runtime. Package manuals,
# translations, Python test files, example wallpapers, and firmware for
# non-x86 SoCs are left out of the image.
rm -rf "$target_dir/usr/lib/python3.14/test" \
	"$target_dir/usr/lib/python3.14/idlelib" \
	"$target_dir/usr/lib/python3.14/tkinter" \
	"$target_dir/usr/share/man" "$target_dir/usr/share/info" \
	"$target_dir/usr/share/doc" "$target_dir/usr/share/locale" \
	"$target_dir/usr/share/hypr"/wall*.png \
	"$target_dir/usr/lib/firmware/dpaa2" \
	"$target_dir/usr/lib/firmware/ti" \
	"$target_dir/usr/lib/firmware/ti-connectivity"
if [ -d "$target_dir/usr/lib/firmware/qcom" ]; then
	find "$target_dir/usr/lib/firmware/qcom" -mindepth 1 -maxdepth 1 \
		! -name aic100 -exec rm -rf {} +
fi
find "$target_dir/usr" -depth -type d -empty -delete 2>/dev/null || true
# Install the OS docs and the separate xenz-util docs in the live root so they
# are readable from the running live system.
mkdir -p "$target_dir/usr/share/doc/xenzmil" "$target_dir/usr/share/doc/xenz-util"
for doc in "$repo_root/README.md" "$repo_root/docs/quick-install.md" \
	"$repo_root/docs/setup.md" "$repo_root/docs/iso.md"; do
	cp "$doc" "$target_dir/usr/share/doc/xenzmil/"
done
for doc in "$xenz_util_root/README.md" "$xenz_util_root"/docs/*.md; do
	cp "$doc" "$target_dir/usr/share/doc/xenz-util/"
done
ln -sfn dash "$target_dir/usr/bin/sh"
# Make sure the base system account and shell files include the bash shell
# and the dhcpcd service user.
# Use Bash as the interactive root login shell in the live image.
sed -i 's#^root:x:0:0:root:/root:/bin/sh$#root:x:0:0:root:/root:/bin/bash#' \
	"$target_dir/etc/passwd"
for login_shell in /bin/sh /bin/dash /bin/bash; do
	if ! grep -qxF "$login_shell" "$target_dir/etc/shells" 2>/dev/null; then
		printf '%s\n' "$login_shell" >> "$target_dir/etc/shells"
	fi
done
# dhcpcd drops privileges to the dhcpcd user when it exists.
if ! grep -q '^dhcpcd:' "$target_dir/etc/passwd"; then
	printf 'dhcpcd:x:101:101:DHCP client:/var/lib/dhcpcd:/bin/false\n' \
		>> "$target_dir/etc/passwd"
fi
if ! grep -q '^dhcpcd:' "$target_dir/etc/group"; then
	printf 'dhcpcd:x:101:\n' >> "$target_dir/etc/group"
fi
if [ -f "$target_dir/etc/shadow" ] && ! grep -q '^dhcpcd:' "$target_dir/etc/shadow"; then
	printf 'dhcpcd:*:::::::\n' >> "$target_dir/etc/shadow"
fi
if ! grep -q '^shadow:' "$target_dir/etc/passwd"; then
	printf 'shadow:x:42:42:Shadow utilities:/var/lib/shadow:/bin/false\n' \
		>> "$target_dir/etc/passwd"
fi
if ! grep -q '^shadow:' "$target_dir/etc/group"; then
	printf 'shadow:x:42:\n' >> "$target_dir/etc/group"
fi
if [ -f "$target_dir/etc/shadow" ] && ! grep -q '^shadow:' "$target_dir/etc/shadow"; then
	printf 'shadow:*:::::::\n' >> "$target_dir/etc/shadow"
fi
# Expose the seed compiler's binutils tools under their common names so
# recipes that call ranlib or ld directly can build packages in the image.
for tool in ar as ld nm objcopy objdump ranlib readelf strip; do
	if [ -x "$bootstrap_host/bin/x86_64-buildroot-linux-gnu-$tool" ]; then
		ln -sfn "/usr/libexec/xenz/bootstrap/host/bin/x86_64-buildroot-linux-gnu-$tool" \
			"$target_dir/usr/bin/$tool"
	fi
done
for compiler in gcc cc; do
	ln -sfn "/usr/libexec/xenz/bootstrap/host/bin/x86_64-buildroot-linux-gnu-gcc.br_real" \
		"$target_dir/usr/bin/$compiler"
done
for compiler in g++ c++; do
	ln -sfn "/usr/libexec/xenz/bootstrap/host/bin/x86_64-buildroot-linux-gnu-g++.br_real" \
		"$target_dir/usr/bin/$compiler"
done
seed_sysroot=$target_dir/usr/libexec/xenz/bootstrap/host/x86_64-buildroot-linux-gnu/sysroot
if [ -f "$seed_sysroot/usr/bin/ldd" ]; then
	install -Dm755 "$seed_sysroot/usr/bin/ldd" "$target_dir/usr/bin/ldd"
fi
if [ -f "$seed_sysroot/sbin/ldconfig" ]; then
	install -Dm755 "$seed_sysroot/sbin/ldconfig" "$target_dir/usr/sbin/ldconfig"
fi
if [ -x /usr/bin/gperf ]; then
	install -m 0755 /usr/bin/gperf "$target_dir/usr/bin/gperf"
fi
if [ -x /usr/bin/help2man ]; then
	install -m 0755 /usr/bin/help2man "$target_dir/usr/bin/help2man"
	sed -i 's/^use Locale::gettext qw(gettext);/BEGIN { eval { require Locale::gettext; 1 } or do { package Locale::gettext; sub domain { bless {}, shift } sub get { return $_[1]; } } }/' \
		"$target_dir/usr/bin/help2man"
fi
# GNU bootstrap scripts check that rsync exists and prints a version, but do
# not run rsync when the recipe uses --gnulib-srcdir. Provide a small stub
# instead of copying a host binary that may need newer CPU instructions.
cat > "$target_dir/usr/bin/rsync" <<'EOF'
#!/bin/sh
if [ "${1:-}" = "--version" ]; then
	echo "rsync  version 3.5.2  protocol version 33"
	exit 0
fi
echo "rsync is not available in this image" >&2
exit 1
EOF
chmod 0755 "$target_dir/usr/bin/rsync"
if command -v ldconfig >/dev/null 2>&1; then
	ldconfig -r "$target_dir" 2>/dev/null || true
fi
# Keep the merged /usr library layout: /lib64 and /usr/lib64 must be
# symlinks to lib so the /lib64/ld-linux-x86-64.so.2 interpreter resolves.
if [ -d "$target_dir/usr/lib64" ] && [ ! -L "$target_dir/usr/lib64" ]; then
	cp -a "$target_dir/usr/lib64/." "$target_dir/usr/lib/"
	rm -rf "$target_dir/usr/lib64"
fi
ln -snf lib "$target_dir/lib64"
ln -snf lib "$target_dir/usr/lib64"

rm -f "$target_dir"/etc/init.d/S* "$target_dir"/etc/init.d/rcS \
	"$target_dir"/etc/init.d/rcK
# Keep an empty inittab because Buildroot's target-finalize hook edits it.
: > "$target_dir/etc/inittab"

if [ ! -e "$target_dir/usr/sbin/init" ]; then
	echo "xenzmil post-build: OpenRC init link missing from target" >&2
	exit 1
fi
