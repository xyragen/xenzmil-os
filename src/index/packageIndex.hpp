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

#include <string>
#include <string_view>
#include <vector>

namespace xenz::index {

struct PackageMetadata {
    std::string category;
    std::string name;
    std::string version;
    std::string description;
    std::string upstreamCommit;
    std::vector<std::string> buildDependencies;
    std::vector<std::string> runtimeDependencies;
};

struct PackageIndex {
    unsigned schema = 1;
    std::vector<PackageMetadata> packages;
};

// Loads and validates a schema 1 Xenz package index YAML file.
PackageIndex loadPackageIndex(const std::string& path);

// Returns packages whose category, name, version, or description contains the
// query, using ASCII case-insensitive matching. An empty query matches all.
std::vector<const PackageMetadata*> searchPackages(const PackageIndex& index,
                                                   std::string_view query);

} // namespace xenz::index
