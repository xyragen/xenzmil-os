// Copyright (C) 2026 Xyragen
// Proprietary Software
// All Rights Reserved.
//
// Use of this software is permitted only as authorized
// under an applicable license agreement.
//
// Unauthorized copying, modification, or redistribution
// of the source code is prohibited.

#include "cli/cli.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vector>

namespace {

void write(const std::filesystem::path& path, const std::string& text) {
    std::ofstream file(path);
    if (!file || !(file << text))
        throw std::runtime_error("cannot write test index");
}

} // namespace

int main() {
    const auto indexPath = std::filesystem::temp_directory_path() /
                           ("xenz-cli-index-" + std::to_string(getpid()) + ".yml");
    try {
        write(indexPath, R"yaml(schema: 1
packages:
  - category: "drivers"
    name: "wayland-nvidia"
    version: "560.12"
    description: "NVIDIA Wayland driver"
    upstream_commit: "0123456789abcdef0123456789abcdef01234567"
)yaml");
        std::ostringstream output;
        std::ostringstream errors;
        const int status = xenz::cli::run(
            {"pkg", "--search", "nvidia", "--index-file", indexPath.string()}, output, errors);
        if (status != 0 || output.str().find("drivers/wayland-nvidia\t560.12") == std::string::npos)
            throw std::runtime_error("package search command failed");
        output.str("");
        output.clear();
        errors.str("");
        errors.clear();
        if (xenz::cli::run({"pkg", "--search"}, output, errors) != 2)
            throw std::runtime_error("missing query was not a usage error");
        if (xenz::cli::run({"pkg", "--search", "nvidia", "--index-file", "/missing/index.yml"},
                           output, errors) != 1)
            throw std::runtime_error("missing index was not a runtime error");
        std::filesystem::remove(indexPath);
        std::cout << "cli tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::filesystem::remove(indexPath);
        std::cerr << error.what() << '\n';
        return 1;
    }
}
