// Copyright (C) 2026 Xyragen
// Proprietary Software
// All Rights Reserved.
//
// Use of this software is permitted only as authorized
// under an applicable license agreement.
//
// Unauthorized copying, modification, or redistribution
// of the source code is prohibited.

#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xenz::config {

struct SystemSettings {
    std::string hostname;
    std::string init = "openrc";
    std::string initSh = "/bin/dash";
    std::string userSh = "/bin/bash";
    std::string initramfs = "dracut";
};

struct RepoSettings {
    std::string index;
    std::string pkgs;
    std::string localIsoPkgs;
    std::string localOverlay;
};

struct ToolchainSettings {
    std::string cc = "gcc";
    std::string cxx = "g++";
    std::string linker = "ld";
    std::string march;
    std::string cflags;
    std::string cxxflags;
    std::string ldflags;
    bool lto = false;
    std::size_t jobs = 1;
};

struct KernelSettings {
    std::string source;
    std::string version;
    std::string config;
    bool localmodconfig = false;
    bool stripDebug = false;
};

struct PackageOverride {
    std::optional<std::string> cc;
    std::optional<std::string> cxx;
    std::optional<std::string> linker;
    std::optional<std::string> cflags;
    std::optional<std::string> cxxflags;
    std::optional<std::string> ldflags;
    std::optional<bool> lto;
    std::optional<std::vector<std::string>> flags;
    std::optional<std::string> version;
};

struct Config {
    SystemSettings system;
    RepoSettings repos;
    ToolchainSettings toolchain;
    KernelSettings kernel;
    std::vector<std::string> flags;
    std::map<std::string, PackageOverride> packages;
};

// Parses the supported xenzmil.conf subset and validates section keys, values,
// package names, and cross-field constraints. Errors include the source label
// and line number where possible.
Config parse(std::string_view text, std::string_view source = "xenzmil.conf");

// Reads a configuration file and applies the same validation as parse().
Config load(const std::string& path);

// Resolves package-specific toolchain settings over global settings, then
// overlays those authoritative values on package build.env entries.
std::map<std::string, std::string>
resolveBuildEnvironment(const Config& config, std::string_view packageName,
                        const std::map<std::string, std::string>& packageBuildEnv = {});

} // namespace xenz::config
