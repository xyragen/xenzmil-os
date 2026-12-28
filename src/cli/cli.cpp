// Copyright (C) 2026 Xyragen
// Proprietary Software
// All Rights Reserved.
//
// Use of this software is permitted only as authorized
// under an applicable license agreement.
//
// Unauthorized copying, modification, or redistribution
// of the source code is prohibited.

#include "cli.hpp"

#include "config/config.hpp"
#include "index/packageIndex.hpp"
#include "repo/sync.hpp"

#include <filesystem>
#include <ostream>
#include <set>
#include <stdexcept>
#include <string_view>

namespace xenz::cli {
namespace {

int usage(std::ostream& errors) {
    errors << "usage: xenz pkg --search <query> [--index-file <path>]\n";
    return 2;
}

int search(const std::vector<std::string>& arguments, std::ostream& output, std::ostream& errors) {
    if (arguments.size() < 3 || arguments[2].empty() || arguments[2].starts_with("--"))
        return usage(errors);
    const std::string query = arguments[2];
    std::vector<std::string> indexPaths;
    for (std::size_t i = 3; i < arguments.size(); ++i) {
        if (arguments[i] == "--index-file") {
            if (i + 1 >= arguments.size() || arguments[i + 1].empty())
                return usage(errors);
            indexPaths.push_back(arguments[++i]);
        } else if (arguments[i].starts_with("--index-file=")) {
            const auto path = arguments[i].substr(std::string_view("--index-file=").size());
            if (path.empty())
                return usage(errors);
            indexPaths.push_back(path);
        } else {
            return usage(errors);
        }
    }
    if (indexPaths.empty()) {
        const auto config = config::load("/etc/xenzmil/xenzmil.conf");
        if (!config.repos.localIsoPkgs.empty())
            indexPaths.push_back(
                (std::filesystem::path(config.repos.localIsoPkgs) / "index.yml").string());
        indexPaths.push_back("/var/db/xenz/index/index.yml");
    }

    std::size_t totalMatches = 0;
    for (const auto& path : indexPaths) {
        const auto index = index::loadPackageIndex(path);
        const auto matches = index::searchPackages(index, query);
        for (const auto* package : matches) {
            output << package->category << '/' << package->name << '\t' << package->version << '\t'
                   << package->description << '\n';
        }
        totalMatches += matches.size();
    }
    if (totalMatches == 0)
        output << "No packages found.\n";
    return 0;
}

} // namespace

int run(const std::vector<std::string>& arguments, std::ostream& output, std::ostream& errors) {
    try {
        if (arguments.size() == 1 && arguments[0] == "sync") {
            const auto settings = config::load("/etc/xenzmil/xenzmil.conf");
            const auto result = repo::sync(settings);
            output << "Synchronized index and package repositories";
            if (result.indexCloned || result.packagesCloned)
                output << " (cloned missing repositories)";
            output << ".\n";
            return 0;
        }
        if (arguments.size() < 2 || arguments[0] != "pkg")
            return usage(errors);
        if (arguments[1] != "--search")
            return usage(errors);
        return search(arguments, output, errors);
    } catch (const std::exception& error) {
        errors << "xenz: " << error.what() << '\n';
        return 1;
    }
}

} // namespace xenz::cli
