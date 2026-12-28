// Copyright (C) 2026 Xyragen
// Proprietary Software
// All Rights Reserved.
//
// Use of this software is permitted only as authorized
// under an applicable license agreement.
//
// Unauthorized copying, modification, or redistribution
// of the source code is prohibited.

#include "sync.hpp"

#include <array>
#include <cerrno>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace xenz::repo {
namespace {

struct ProcessResult {
    int status;
    std::string output;
};

ProcessResult run(const std::vector<std::string>& arguments,
                  const std::filesystem::path& workingDirectory) {
    int pipeFds[2];
    if (pipe(pipeFds) != 0)
        throw std::runtime_error("cannot create Git output pipe");
    const pid_t child = fork();
    if (child < 0) {
        close(pipeFds[0]);
        close(pipeFds[1]);
        throw std::runtime_error("cannot start Git");
    }
    if (child == 0) {
        close(pipeFds[0]);
        dup2(pipeFds[1], STDOUT_FILENO);
        dup2(pipeFds[1], STDERR_FILENO);
        close(pipeFds[1]);
        if (!workingDirectory.empty() && chdir(workingDirectory.c_str()) != 0)
            _exit(125);
        setenv("GIT_TERMINAL_PROMPT", "0", 1);
        setenv("GIT_CONFIG_NOSYSTEM", "1", 1);
        setenv("GIT_CONFIG_GLOBAL", "/dev/null", 1);
        setenv("GIT_ALLOW_PROTOCOL", "https:ssh:git:file", 1);
        std::vector<char*> argv;
        for (const auto& argument : arguments)
            argv.push_back(const_cast<char*>(argument.c_str()));
        argv.push_back(nullptr);
        execvp(argv.front(), argv.data());
        _exit(errno == ENOENT ? 127 : 126);
    }
    close(pipeFds[1]);
    std::string output;
    std::array<char, 4096> buffer{};
    ssize_t count;
    while ((count = read(pipeFds[0], buffer.data(), buffer.size())) > 0)
        output.append(buffer.data(), static_cast<std::size_t>(count));
    close(pipeFds[0]);
    int status = 0;
    while (waitpid(child, &status, 0) < 0) {
        if (errno == EINTR)
            continue;
        throw std::runtime_error("cannot wait for Git");
    }
    if (WIFEXITED(status))
        return {WEXITSTATUS(status), std::move(output)};
    return {128 + (WIFSIGNALED(status) ? WTERMSIG(status) : 0), std::move(output)};
}

std::filesystem::path canonicalPath(const std::filesystem::path& path) {
    std::error_code error;
    const auto result = std::filesystem::canonical(path, error);
    if (error)
        throw std::runtime_error("cannot resolve repository path");
    return result;
}

bool syncOne(const std::string& remote, const std::filesystem::path& destination,
             const std::filesystem::path& parent) {
    if (remote.empty())
        throw std::runtime_error("repository URL is empty");
    std::error_code error;
    const auto status = std::filesystem::symlink_status(destination, error);
    const bool exists = !error && std::filesystem::exists(status);
    if (exists) {
        if (std::filesystem::is_symlink(status) || !std::filesystem::is_directory(status))
            throw std::runtime_error("repository destination is not a regular directory");
        const auto top =
            run({"git", "-C", destination.string(), "rev-parse", "--show-toplevel"}, {});
        if (top.status != 0)
            throw std::runtime_error("repository destination is not a Git clone");
        auto topPath = top.output;
        while (!topPath.empty() && (topPath.back() == '\n' || topPath.back() == '\r'))
            topPath.pop_back();
        if (canonicalPath(topPath) != canonicalPath(destination))
            throw std::runtime_error("repository destination resolves outside its configured path");
        const auto changes = run(
            {"git", "-C", destination.string(), "status", "--porcelain", "--untracked-files=all"},
            {});
        if (changes.status != 0)
            throw std::runtime_error("cannot inspect repository state");
        if (!changes.output.empty())
            throw std::runtime_error("repository has local changes; refusing to sync");
        const auto update = run({"git", "-C", destination.string(), "pull", "--ff-only"}, {});
        if (update.status != 0)
            throw std::runtime_error("Git fast-forward update failed");
        return false;
    }

    static unsigned sequence = 0;
    std::filesystem::path temporary;
    do {
        temporary = parent / (destination.filename().string() + ".new." + std::to_string(getpid()) +
                              "." + std::to_string(++sequence));
    } while (std::filesystem::exists(temporary));
    const auto clone = run({"git", "clone", "--", remote, temporary.string()}, parent);
    if (clone.status != 0) {
        std::filesystem::remove_all(temporary, error);
        throw std::runtime_error("Git clone failed");
    }
    std::filesystem::rename(temporary, destination, error);
    if (error) {
        std::filesystem::remove_all(temporary, error);
        throw std::runtime_error("cannot activate cloned repository");
    }
    return true;
}

} // namespace

SyncResult sync(const config::Config& config, const std::filesystem::path& root) {
    std::error_code error;
    std::filesystem::create_directories(root, error);
    if (error)
        throw std::runtime_error("cannot create repository database directory");
    if (std::filesystem::is_symlink(std::filesystem::symlink_status(root, error)))
        throw std::runtime_error("repository database directory cannot be a symlink");
    const auto parent = canonicalPath(root);
    SyncResult result;
    result.indexCloned = syncOne(config.repos.index, parent / "index", parent);
    result.packagesCloned = syncOne(config.repos.pkgs, parent / "pkgs", parent);
    return result;
}

} // namespace xenz::repo
