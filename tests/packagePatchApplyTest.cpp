// Copyright (C) 2026 Xyragen
// Proprietary Software
// All Rights Reserved.
//
// Use of this software is permitted only as authorized
// under an applicable license agreement.
//
// Unauthorized copying, modification, or redistribution
// of the source code is prohibited.

#include "pkg/packagePatch.hpp"

#include <array>
#include <cerrno>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace {

struct ProcessResult {
    int status;
    std::string output;
};

ProcessResult run(const std::vector<std::string>& arguments, const std::filesystem::path& cwd) {
    int pipeFds[2];
    if (pipe(pipeFds) != 0)
        throw std::runtime_error("pipe failed");
    const pid_t child = fork();
    if (child < 0) {
        close(pipeFds[0]);
        close(pipeFds[1]);
        throw std::runtime_error("fork failed");
    }
    if (child == 0) {
        close(pipeFds[0]);
        dup2(pipeFds[1], STDOUT_FILENO);
        dup2(pipeFds[1], STDERR_FILENO);
        close(pipeFds[1]);
        if (chdir(cwd.c_str()) != 0)
            _exit(125);
        std::vector<char*> argv;
        for (const auto& argument : arguments)
            argv.push_back(const_cast<char*>(argument.c_str()));
        argv.push_back(nullptr);
        execvp(argv.front(), argv.data());
        _exit(127);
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
        throw std::runtime_error("waitpid failed");
    }
    if (!WIFEXITED(status))
        throw std::runtime_error("test subprocess terminated by signal");
    return {WEXITSTATUS(status), std::move(output)};
}

std::string git(const std::filesystem::path& cwd, std::initializer_list<std::string> args) {
    std::vector<std::string> command{"git"};
    command.insert(command.end(), args.begin(), args.end());
    const auto result = run(command, cwd);
    if (result.status != 0)
        throw std::runtime_error("git failed: " + result.output);
    return result.output;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "expected path to packagepatch executable\n";
        return 2;
    }
    const auto root = std::filesystem::temp_directory_path() /
                      ("xenz-packagepatch-test-" + std::to_string(getpid()));
    try {
        std::filesystem::remove_all(root);
        const auto upstream = root / "upstream";
        const auto package = root / "package";
        const auto work = root / "prepared source";
        std::filesystem::create_directories(upstream);
        std::filesystem::create_directories(package);
        git(upstream, {"init", "-q"});
        git(upstream, {"config", "user.email", "test@example.invalid"});
        git(upstream, {"config", "user.name", "Packagepatch test"});
        {
            std::ofstream source(upstream / "source.txt");
            source << "pinned upstream source\n";
        }
        git(upstream, {"add", "source.txt"});
        git(upstream, {"commit", "-qm", "initial source"});
        const auto commit = git(upstream, {"rev-parse", "HEAD"});
        const std::string hash = commit.substr(0, commit.find_first_of("\r\n"));
        {
            std::ofstream config(package / "pkg_config.yml");
            config << "name: sample\n"
                   << "version: \"1.0\"\n"
                   << "upstream:\n"
                   << "  url: \"" << upstream.string() << "\"\n"
                   << "  type: git\n"
                   << "  commit: " << hash << "\n"
                   << "overlay:\n"
                   << "  target_version: \"1.0\"\n"
                   << "  target_commit: " << hash << "\n"
                   << "  patches: []\n"
                   << "  strip_paths: []\n";
        }

        const int status = xenz::pkg::applyPackagePatch((package / "pkg_config.yml").string(),
                                                        work.string(), argv[1]);
        if (status != 0)
            throw std::runtime_error("packagepatch apply returned " + std::to_string(status));
        std::ifstream prepared(work / "source.txt");
        std::string contents;
        std::getline(prepared, contents);
        if (contents != "pinned upstream source")
            throw std::runtime_error("apply did not prepare the pinned source tree");
        std::filesystem::remove_all(root);
        std::cout << "packagepatch apply integration passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::filesystem::remove_all(root);
        std::cerr << error.what() << '\n';
        return 1;
    }
}
