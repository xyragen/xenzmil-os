// Copyright (C) 2026 Xyragen
// Proprietary Software
// All Rights Reserved.
//
// Use of this software is permitted only as authorized
// under an applicable license agreement.
//
// Unauthorized copying, modification, or redistribution
// of the source code is prohibited.

#include "packagePatch.hpp"

#include <cerrno>
#include <stdexcept>
#include <string>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace xenz::pkg {
namespace {

void validateArgument(std::string_view value, const char* name) {
    if (value.empty())
        throw std::invalid_argument(std::string(name) + " cannot be empty");
    if (value.find('\0') != std::string_view::npos)
        throw std::invalid_argument(std::string(name) + " cannot contain a NUL byte");
}

} // namespace

int applyPackagePatch(std::string_view configPath, std::string_view workDir,
                      std::string_view executable) {
    validateArgument(configPath, "config path");
    validateArgument(workDir, "work directory");
    validateArgument(executable, "packagepatch executable");

    std::vector<std::string> arguments{std::string(executable), "apply",     "--config",
                                       std::string(configPath), "--workdir", std::string(workDir)};
    std::vector<char*> argv;
    argv.reserve(arguments.size() + 1);
    for (auto& argument : arguments)
        argv.push_back(argument.data());
    argv.push_back(nullptr);

    const pid_t child = fork();
    if (child < 0)
        throw std::runtime_error("cannot start packagepatch: fork failed");
    if (child == 0) {
        execvp(argv.front(), argv.data());
        _exit(errno == ENOENT ? 127 : 126);
    }

    int status = 0;
    while (waitpid(child, &status, 0) < 0) {
        if (errno == EINTR)
            continue;
        throw std::runtime_error("cannot wait for packagepatch process");
    }
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);
    return 1;
}

} // namespace xenz::pkg
