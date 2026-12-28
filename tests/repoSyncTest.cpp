// Copyright (C) 2026 Xyragen
// Proprietary Software
// All Rights Reserved.
//
// Use of this software is permitted only as authorized
// under an applicable license agreement.
//
// Unauthorized copying, modification, or redistribution
// of the source code is prohibited.

#include "repo/sync.hpp"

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

int run(const std::filesystem::path& cwd, std::vector<std::string> arguments) {
    const pid_t child = fork();
    if (child < 0)
        throw std::runtime_error("fork failed");
    if (child == 0) {
        if (chdir(cwd.c_str()) != 0)
            _exit(125);
        std::vector<char*> argv;
        for (auto& argument : arguments)
            argv.push_back(argument.data());
        argv.push_back(nullptr);
        execvp(argv.front(), argv.data());
        _exit(127);
    }
    int status = 0;
    while (waitpid(child, &status, 0) < 0) {
        if (errno == EINTR)
            continue;
        throw std::runtime_error("waitpid failed");
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128;
}

void git(const std::filesystem::path& cwd, std::initializer_list<std::string> args) {
    std::vector<std::string> command{"git"};
    command.insert(command.end(), args.begin(), args.end());
    if (run(cwd, std::move(command)) != 0)
        throw std::runtime_error("Git fixture command failed");
}

void write(const std::filesystem::path& path, const std::string& contents) {
    std::ofstream output(path);
    if (!output || !(output << contents))
        throw std::runtime_error("cannot write fixture file");
}

std::string read(const std::filesystem::path& path) {
    std::ifstream input(path);
    std::string value;
    std::getline(input, value);
    return value;
}

void makeRemote(const std::filesystem::path& root, const std::string& name,
                const std::string& initial) {
    const auto bare = root / (name + ".git");
    const auto seed = root / (name + "-seed");
    std::filesystem::create_directories(seed);
    git(root, {"init", "--bare", "-q", bare.string()});
    git(root, {"--git-dir", bare.string(), "symbolic-ref", "HEAD", "refs/heads/main"});
    git(seed, {"init", "-q", "-b", "main"});
    git(seed, {"config", "user.email", "sync-test@example.invalid"});
    git(seed, {"config", "user.name", "Sync test"});
    write(seed / "content.txt", initial);
    git(seed, {"add", "content.txt"});
    git(seed, {"commit", "-qm", "initial"});
    git(seed, {"remote", "add", "origin", bare.string()});
    git(seed, {"push", "-qu", "origin", "main"});
}

} // namespace

int main() {
    const auto root =
        std::filesystem::temp_directory_path() / ("xenz-sync-test-" + std::to_string(getpid()));
    try {
        std::filesystem::create_directories(root);
        const auto sources = root / "sources";
        std::filesystem::create_directories(sources);
        makeRemote(sources, "index", "old index\n");
        makeRemote(sources, "pkgs", "old packages\n");
        xenz::config::Config config;
        config.repos.index = (sources / "index.git").string();
        config.repos.pkgs = (sources / "pkgs.git").string();
        const auto database = root / "database";

        const auto first = xenz::repo::sync(config, database);
        if (!first.indexCloned || !first.packagesCloned)
            throw std::runtime_error("initial repositories were not cloned");
        const auto indexSeed = sources / "index-seed";
        write(indexSeed / "content.txt", "updated index\n");
        git(indexSeed, {"commit", "-qam", "update index"});
        git(indexSeed, {"push", "-q", "origin", "main"});
        const auto second = xenz::repo::sync(config, database);
        if (second.indexCloned || second.packagesCloned)
            throw std::runtime_error("existing repositories were reported as cloned");
        if (read(database / "index" / "content.txt") != "updated index")
            throw std::runtime_error("repository did not fast-forward");

        write(database / "pkgs" / "local-change", "keep me\n");
        try {
            xenz::repo::sync(config, database);
            throw std::runtime_error("local repository changes were accepted");
        } catch (const std::runtime_error& error) {
            if (std::string(error.what()) == "local repository changes were accepted")
                throw;
        }
        if (!std::filesystem::exists(database / "pkgs" / "local-change"))
            throw std::runtime_error("local change was removed");
        std::filesystem::remove_all(root);
        std::cout << "repository sync tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::filesystem::remove_all(root);
        std::cerr << error.what() << '\n';
        return 1;
    }
}
