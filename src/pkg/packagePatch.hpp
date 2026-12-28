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

#include <string_view>

namespace xenz::pkg {

// Runs packagepatch apply for a package configuration and an empty workspace.
// Returns the child exit status, or throws when the process cannot be started
// or waited for. The default executable is resolved through PATH.
int applyPackagePatch(std::string_view configPath, std::string_view workDir,
                      std::string_view executable = "packagepatch");

} // namespace xenz::pkg
