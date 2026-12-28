# Configuration

The first implemented configuration slice is a strict parser for
`/etc/xenzmil/xenzmil.conf`. It accepts one setting per line, `#` comments,
double quoted strings, booleans, positive decimal `jobs`, and arrays of quoted
strings. Unknown sections and keys, repeated sections or keys, malformed
values, and invalid package names are rejected with a source and line number.

Supported sections are `[system]`, `[repos]`, `[toolchain]`, `[kernel]`,
`[flags]`, and `[package."category/name"]`. The parser supplies these defaults:
OpenRC, `/bin/dash`, `/bin/bash`, dracut, gcc, g++, ld, LTO disabled, and one
build job. `system.init` accepts `openrc`, `runit`, `s6`, or `dinit`. Shell
paths must be absolute.

Example:

```ini
[system]
hostname = "xenzbox"
init = "openrc"
init_sh = "/bin/dash"
user_sh = "/bin/bash"
initramfs = "dracut"

[repos]
index = "https://example.invalid/xenzmil-index.git"
pkgs = "https://example.invalid/xenz-pkg-repo.git"
local_iso_pkgs = "/var/cache/xenz/local"
local_overlay = "/var/db/xenz/pkgs"

[toolchain]
cc = "gcc"
cxx = "g++"
linker = "ld"
march = "native"
cflags = "-O2 -pipe"
cxxflags = "-O2 -pipe"
ldflags = ""
lto = false
jobs = 8

[kernel]
source = "https://git.kernel.org/pub/scm/linux/kernel/git/stable/linux.git"
version = "6.12"
config = "/etc/xenzmil/kernel.config"
localmodconfig = false
strip_debug = false

[flags]
global = ["wayland", "pipewire", "-systemd"]

[package."drivers/wayland-nvidia"]
cc = "gcc"
cflags = "-O2 -pipe"
flags = ["wayland", "vulkan"]
version = "560.12"
```

The C++ API is in `src/config/config.hpp`. `parse(text, source)` returns a
validated `Config`; `load(path)` reads a file and returns the same model. A
`PackageOverride` uses optional fields so callers can layer package settings
over global toolchain and feature flag settings without losing whether a field
was specified.

`resolveBuildEnvironment(config, packageName, packageBuildEnv)` constructs the
environment for package build commands. It starts with entries from the
package's `build.env`, then writes the effective `CC`, `CXX`, `LD`, `CFLAGS`,
`CXXFLAGS`, `LDFLAGS`, `LTO`, `MAKEFLAGS`, and `USE` values from the system
configuration. Package toolchain values replace the corresponding global
value. `march` and enabled LTO append their compiler and linker options.
Package feature flags are applied after global flags; the package setting for
the same feature replaces the global one. The resolved `USE` value is a
space-separated list, and `MAKEFLAGS` is set to `-j<jobs>`.

The package preparation API in `src/pkg/packagePatch.hpp` invokes only
`packagepatch apply --config <pkg_config.yml> --workdir <build_dir>`. It uses
`execvp`, so paths are passed as individual arguments and are not interpreted
by a shell. The child exit status is returned to the caller. Package build and
install commands remain outside this API.

`src/pkg/packageConfig.hpp` parses the package build fields after preparation.
It accepts the canonical nested `build` mapping and packagepatch's supported
top-level aliases, checks environment names and scalar values, rejects
conflicting aliases and unknown build keys, and prevents `build.workdir` from
escaping the prepared source tree. YAML syntax is parsed with libyaml. The
complete package schema and patch validation still happen in `packagepatch
apply` before this parser is used.

Build and run the parser tests with:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```
