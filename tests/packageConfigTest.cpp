// Copyright (C) 2026 Xyragen
// Proprietary Software
// All Rights Reserved.
//
// Use of this software is permitted only as authorized
// under an applicable license agreement.
//
// Unauthorized copying, modification, or redistribution
// of the source code is prohibited.

#include "pkg/packageConfig.hpp"

#include <cstdlib>
#include <iostream>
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
        const auto settings = xenz::pkg::parsePackageBuildConfig(R"yaml(
name: sample
version: "2.1"
upstream:
  url: https://example.invalid/sample.git
build:
  env:
    MESON_WRAP_MODE: nodownload
    BUILD_NUMBER: 12
  workdir: source
  steps:
    - ./configure --prefix=/usr
    - make
  install_steps: [make install]
)yaml");
        require(settings.env.at("MESON_WRAP_MODE") == "nodownload", "build.env parse failed");
        require(settings.env.at("BUILD_NUMBER") == "12", "scalar environment value parse failed");
        require(settings.workDir == "source", "build.workdir parse failed");
        require(settings.steps.size() == 2 && settings.steps[1] == "make",
                "build.steps parse failed");
        require(settings.installSteps.size() == 1 && settings.installSteps[0] == "make install",
                "build.install_steps parse failed");

        const auto aliases = xenz::pkg::parsePackageBuildConfig(R"yaml(
name: sample
version: "2.1"
commands: [make]
install_commands:
  - make install
)yaml");
        require(aliases.steps.size() == 1 && aliases.installSteps.size() == 1,
                "flat aliases parse failed");
        requireFailure(
            [] { xenz::pkg::parsePackageBuildConfig("build:\n  workdir: ../outside\n"); },
            "unsafe workdir accepted");
        requireFailure(
            [] {
                xenz::pkg::parsePackageBuildConfig(
                    "build:\n  steps: [make]\n  commands: [ninja]\n");
            },
            "conflicting step aliases accepted");
        requireFailure([] { xenz::pkg::parsePackageBuildConfig("build:\n  env: [bad]\n"); },
                       "non mapping build.env accepted");
        requireFailure([] { xenz::pkg::parsePackageBuildConfig("build:\n  mystery: true\n"); },
                       "unknown build key accepted");
        requireFailure(
            [] { xenz::pkg::parsePackageBuildConfig("build:\n  steps: [make]\nenv: {}\n"); },
            "mixed build section and aliases accepted");
        requireFailure([] { xenz::pkg::parsePackageBuildConfig("build: {}\n---\nbuild: {}\n"); },
                       "multiple YAML documents accepted");
        std::cout << "package config tests passed\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
