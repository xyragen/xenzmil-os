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

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace xenz::pkg {

struct PackageBuildSettings {
    std::map<std::string, std::string> env;
    std::string workDir = ".";
    std::vector<std::string> steps;
    std::vector<std::string> installSteps;
};

// Parses build.env, build.workdir, build.steps, and build.install_steps from
// canonical packagepatch YAML. Legacy top-level build aliases are accepted.
// Invalid types, duplicate aliases, and unsafe workdir paths throw.
PackageBuildSettings parsePackageBuildConfig(std::string_view yaml,
                                             std::string_view source = "pkg_config.yml");

// Reads a package config file and extracts its validated build settings.
PackageBuildSettings loadPackageBuildConfig(const std::string& path);

} // namespace xenz::pkg
