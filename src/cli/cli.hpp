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

#include <iosfwd>
#include <string>
#include <vector>

namespace xenz::cli {

// Dispatches a command and writes user output to the supplied streams.
// Returns 0 on success, 1 on runtime failure, and 2 on usage errors.
int run(const std::vector<std::string>& arguments, std::ostream& output, std::ostream& errors);

} // namespace xenz::cli
