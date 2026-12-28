// Copyright (C) 2026 Xyragen
// Proprietary Software
// All Rights Reserved.
//
// Use of this software is permitted only as authorized
// under an applicable license agreement.
//
// Unauthorized copying, modification, or redistribution
// of the source code is prohibited.

#include "index/packageIndex.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <unistd.h>

namespace {

void write(const std::filesystem::path& path, const std::string& contents) {
    std::ofstream output(path, std::ios::binary);
    if (!output || !(output << contents))
        throw std::runtime_error("cannot write index fixture");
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
    const auto path = std::filesystem::temp_directory_path() /
                      ("xenz-index-test-" + std::to_string(getpid()) + ".yml");
    try {
        write(path, R"yaml(schema: 1
packages:
  - category: "drivers"
    name: "wayland-nvidia"
    version: "560.12"
    description: "NVIDIA Wayland driver"
    upstream_commit: "0123456789abcdef0123456789abcdef01234567"
  - category: "sys-apps"
    name: "example"
    version: "1.0"
    description: "Example utility"
    upstream_commit: "abcdef0123456789abcdef0123456789abcdef01"
)yaml");
        const auto index = xenz::index::loadPackageIndex(path.string());
        if (index.packages.size() != 2)
            throw std::runtime_error("package count mismatch");
        if (!index.packages[0].buildDependencies.empty())
            throw std::runtime_error("schema 1 should default dependencies to empty");
        const auto nvidia = xenz::index::searchPackages(index, "NVIDIA");
        if (nvidia.size() != 1 || nvidia.front()->name != "wayland-nvidia")
            throw std::runtime_error("case insensitive search failed");
        if (xenz::index::searchPackages(index, "sys-apps").size() != 1)
            throw std::runtime_error("category search failed");
        if (xenz::index::searchPackages(index, "").size() != 2)
            throw std::runtime_error("empty query should match all packages");

        write(path, "schema: 3\npackages: []\n");
        requireFailure([&] { xenz::index::loadPackageIndex(path.string()); },
                       "unknown schema accepted");
        write(path, R"yaml(schema: 1
packages:
  - category: "sys-apps"
    name: "example"
    version: "1"
    description: "first"
    upstream_commit: "0123456789abcdef0123456789abcdef01234567"
  - category: "sys-apps"
    name: "example"
    version: "2"
    description: "duplicate"
    upstream_commit: "abcdef0123456789abcdef0123456789abcdef01"
)yaml");
        requireFailure([&] { xenz::index::loadPackageIndex(path.string()); },
                       "duplicate package accepted");
        write(path, "schema: 1\npackages: []\n");
        if (!xenz::index::loadPackageIndex(path.string()).packages.empty())
            throw std::runtime_error("empty index did not load");
        write(path, R"yaml(schema: 2
packages:
  - category: "sys-apps"
    name: "example"
    version: "1"
    description: "Example"
    upstream_commit: "0123456789abcdef0123456789abcdef01234567"
    build_dependencies: ["sys-devel/meson"]
    runtime_dependencies: ["sys-libs/glibc"]
)yaml");
        const auto withDependencies = xenz::index::loadPackageIndex(path.string());
        if (withDependencies.schema != 2 ||
            withDependencies.packages[0].buildDependencies.size() != 1 ||
            withDependencies.packages[0].runtimeDependencies[0] != "sys-libs/glibc")
            throw std::runtime_error("schema 2 dependency fields did not load");
        std::filesystem::remove(path);
        std::cout << "package index tests passed\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::filesystem::remove(path);
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
