// Copyright (C) 2026 Xyragen
// Proprietary Software
// All Rights Reserved.
//
// Use of this software is permitted only as authorized
// under an applicable license agreement.
//
// Unauthorized copying, modification, or redistribution
// of the source code is prohibited.

#include "config/config.hpp"

#include <cstdlib>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>

namespace {

void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

template <typename Function> void requireFailure(Function&& function, const char* message) {
    try {
        function();
    } catch (const std::runtime_error&) {
        return;
    }
    throw std::runtime_error(message);
}

} // namespace

int main() {
    try {
        const auto config = xenz::config::parse(R"conf(
[system]
hostname = "xenzbox"
init = "dinit"
init_sh = "/bin/dash"

[toolchain]
cc = "clang"
cxx = "clang++"
cflags = "-O2 -pipe"
cxxflags = "-O2 -pipe"
lto = true
jobs = 8

[flags]
global = ["wayland", "vulkan", "-systemd"]

[package."drivers/wayland-nvidia"]
cc = "gcc"
cflags = "-O3"
flags = ["wayland", "nvidia"]
version = "560.12"
)conf",
                                                "valid fixture");

        require(config.system.hostname == "xenzbox", "hostname parse failed");
        require(config.system.init == "dinit", "init parse failed");
        require(config.toolchain.cc == "clang", "compiler parse failed");
        require(config.toolchain.lto, "LTO parse failed");
        require(config.toolchain.jobs == 8, "jobs parse failed");
        require(config.flags.size() == 3 && config.flags[2] == "-systemd",
                "global flags parse failed");
        const auto& package = config.packages.at("drivers/wayland-nvidia");
        require(package.cflags && *package.cflags == "-O3", "package flags parse failed");
        require(package.version && *package.version == "560.12", "package version parse failed");

        const auto environment = xenz::config::resolveBuildEnvironment(
            config, "drivers/wayland-nvidia",
            {{"MESON_WRAP_MODE", "nodownload"}, {"CC", "ignored"}});
        require(environment.at("CC") == "gcc", "package compiler override failed");
        require(environment.at("CFLAGS") == "-O3 -flto", "package CFLAGS resolution failed");
        require(environment.at("CXXFLAGS") == "-O2 -pipe -flto",
                "global CXXFLAGS resolution failed");
        require(environment.at("LDFLAGS") == "-flto", "LTO linker flags resolution failed");
        require(environment.at("MAKEFLAGS") == "-j8", "parallel job resolution failed");
        require(environment.at("USE") == "wayland vulkan -systemd nvidia",
                "package USE flags resolution failed");
        require(environment.at("MESON_WRAP_MODE") == "nodownload", "package build.env entry lost");

        requireFailure([] { xenz::config::parse("[unknown]\nx = 1\n"); },
                       "unknown section accepted");
        requireFailure([] { xenz::config::parse("[system]\ninit = \"systemd\"\n"); },
                       "invalid init accepted");
        requireFailure([] { xenz::config::parse("[toolchain]\njobs = 0\n"); },
                       "zero jobs accepted");
        requireFailure(
            [] { xenz::config::parse("[system]\ninit = \"openrc\"\ninit = \"runit\"\n"); },
            "duplicate key accepted");
        requireFailure([] { xenz::config::parse("[package.\"bad/name/extra\"]\ncc = \"gcc\"\n"); },
                       "invalid package name accepted");
        requireFailure([] { xenz::config::parse("[flags]\nglobal = [\"\"]\n"); },
                       "empty feature flag accepted");
        std::cout << "config tests passed\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
