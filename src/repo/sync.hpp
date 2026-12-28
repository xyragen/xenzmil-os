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

#include "config/config.hpp"

#include <filesystem>

namespace xenz::repo {

struct SyncResult {
    bool indexCloned = false;
    bool packagesCloned = false;
};

// Clones missing configured repositories and fast-forwards clean existing
// clones under root. Local modifications and non-repository destinations are
// rejected. Each repository update is handled independently.
SyncResult sync(const config::Config& config, const std::filesystem::path& root = "/var/db/xenz");

} // namespace xenz::repo
