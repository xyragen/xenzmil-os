// Copyright (C) 2026 Xyragen
// Proprietary Software
// All Rights Reserved.
//
// Use of this software is permitted only as authorized
// under an applicable license agreement.
//
// Unauthorized copying, modification, or redistribution
// of the source code is prohibited.

#include "config.hpp"

#include <charconv>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace xenz::config {
namespace {

std::string trim(std::string_view value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos)
        return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    return std::string(value.substr(first, last - first + 1));
}

[[noreturn]] void fail(std::string_view source, std::size_t line, std::string_view message) {
    throw std::runtime_error(std::string(source) + ":" + std::to_string(line) + ": " +
                             std::string(message));
}

std::string parseString(std::string_view input, std::string_view source, std::size_t line) {
    const std::string value = trim(input);
    if (value.size() < 2 || value.front() != '"' || value.back() != '"')
        fail(source, line, "expected a double quoted string");

    std::string result;
    result.reserve(value.size() - 2);
    for (std::size_t i = 1; i + 1 < value.size(); ++i) {
        const char c = value[i];
        if (c == '"')
            fail(source, line, "unescaped quote in string");
        if (c != '\\') {
            if (c == '\0' || c == '\n' || c == '\r')
                fail(source, line, "control character in string");
            result.push_back(c);
            continue;
        }
        if (++i + 1 >= value.size())
            fail(source, line, "unfinished string escape");
        switch (value[i]) {
        case '"':
            result.push_back('"');
            break;
        case '\\':
            result.push_back('\\');
            break;
        case 'n':
            result.push_back('\n');
            break;
        case 't':
            result.push_back('\t');
            break;
        default:
            fail(source, line, "unsupported string escape");
        }
    }
    return result;
}

std::size_t findOutsideQuotes(std::string_view value, char wanted) {
    bool quoted = false;
    bool escaped = false;
    int brackets = 0;
    for (std::size_t i = 0; i < value.size(); ++i) {
        const char c = value[i];
        if (quoted) {
            if (escaped)
                escaped = false;
            else if (c == '\\')
                escaped = true;
            else if (c == '"')
                quoted = false;
            continue;
        }
        if (c == '"')
            quoted = true;
        else if (c == '[')
            ++brackets;
        else if (c == ']')
            --brackets;
        else if (c == wanted && brackets == 0)
            return i;
    }
    return std::string_view::npos;
}

std::string withoutComment(std::string_view line) {
    const auto position = findOutsideQuotes(line, '#');
    return trim(position == std::string_view::npos ? line : line.substr(0, position));
}

bool parseBool(std::string_view input, std::string_view source, std::size_t line) {
    const auto value = trim(input);
    if (value == "true")
        return true;
    if (value == "false")
        return false;
    fail(source, line, "expected true or false");
}

std::vector<std::string> parseStringArray(std::string_view input, std::string_view source,
                                          std::size_t line) {
    const auto value = trim(input);
    if (value.size() < 2 || value.front() != '[' || value.back() != ']')
        fail(source, line, "expected an array of strings");
    std::vector<std::string> result;
    std::size_t start = 1;
    while (start < value.size() - 1) {
        while (start < value.size() - 1 &&
               (value[start] == ' ' || value[start] == '\t' || value[start] == ','))
            ++start;
        if (start == value.size() - 1)
            break;
        if (value[start] != '"')
            fail(source, line, "array entries must be quoted strings");
        bool escaped = false;
        std::size_t end = start + 1;
        for (; end < value.size() - 1; ++end) {
            const char c = value[end];
            if (escaped)
                escaped = false;
            else if (c == '\\')
                escaped = true;
            else if (c == '"')
                break;
        }
        if (end >= value.size() - 1)
            fail(source, line, "unterminated array string");
        result.push_back(
            parseString(std::string_view(value).substr(start, end - start + 1), source, line));
        start = end + 1;
        while (start < value.size() - 1 && (value[start] == ' ' || value[start] == '\t'))
            ++start;
        if (start < value.size() - 1 && value[start] != ',')
            fail(source, line, "expected a comma between array entries");
        if (start < value.size() - 1)
            ++start;
    }
    return result;
}

std::size_t parseJobs(std::string_view input, std::string_view source, std::size_t line) {
    const auto value = trim(input);
    std::size_t jobs = 0;
    const auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), jobs);
    if (ec != std::errc{} || ptr != value.data() + value.size() || jobs == 0)
        fail(source, line, "jobs must be a positive integer");
    return jobs;
}

std::string parsePackageSection(std::string_view header, std::string_view source,
                                std::size_t line) {
    constexpr std::string_view prefix = "package.";
    if (!header.starts_with(prefix))
        fail(source, line, "invalid package section");
    const auto name = parseString(header.substr(prefix.size()), source, line);
    const auto slash = name.find('/');
    if (slash == std::string::npos || slash == 0 || slash + 1 == name.size() ||
        name.find('/', slash + 1) != std::string::npos)
        fail(source, line, "package section must be [package.\"category/name\"]");
    for (const char c : name) {
        const bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                           (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '+' || c == '.' ||
                           c == '/';
        if (!valid)
            fail(source, line, "invalid character in package section name");
    }
    return name;
}

void checkFlags(const std::vector<std::string>& flags, std::string_view source, std::size_t line) {
    std::set<std::string> seen;
    for (const auto& flag : flags) {
        const std::string_view name = !flag.empty() && flag.front() == '-'
                                          ? std::string_view(flag).substr(1)
                                          : std::string_view(flag);
        if (name.empty())
            fail(source, line, "feature flags cannot be empty");
        for (const char c : name) {
            const bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                               (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '+' ||
                               c == '.';
            if (!valid)
                fail(source, line, "invalid character in feature flag");
        }
        if (!seen.insert(flag).second)
            fail(source, line, "duplicate feature flag");
    }
}

} // namespace

Config parse(std::string_view text, std::string_view source) {
    Config result;
    std::string section;
    std::string package;
    std::set<std::string> sections;
    std::set<std::string> keys;
    std::size_t lineNumber = 0;
    std::size_t offset = 0;
    while (offset <= text.size()) {
        ++lineNumber;
        const auto end = text.find('\n', offset);
        const auto raw = text.substr(offset, end == std::string_view::npos ? text.size() - offset
                                                                           : end - offset);
        offset = end == std::string_view::npos ? text.size() + 1 : end + 1;
        const auto line = withoutComment(raw);
        if (line.empty())
            continue;

        if (line.front() == '[') {
            if (line.size() < 3 || line.back() != ']')
                fail(source, lineNumber, "malformed section header");
            const std::string header = trim(std::string_view(line).substr(1, line.size() - 2));
            package.clear();
            if (header == "system" || header == "repos" || header == "toolchain" ||
                header == "kernel" || header == "flags") {
                section = header;
            } else if (header.starts_with("package.")) {
                section = "package";
                package = parsePackageSection(header, source, lineNumber);
            } else {
                fail(source, lineNumber, "unknown section " + header);
            }
            const std::string unique = section == "package" ? "package." + package : section;
            if (!sections.insert(unique).second)
                fail(source, lineNumber, "duplicate section " + unique);
            continue;
        }

        const auto equals = findOutsideQuotes(line, '=');
        if (equals == std::string::npos)
            fail(source, lineNumber, "expected key = value");
        const auto key = trim(std::string_view(line).substr(0, equals));
        const auto value = trim(std::string_view(line).substr(equals + 1));
        if (key.empty() || value.empty())
            fail(source, lineNumber, "key and value must be nonempty");
        const std::string fullKey = section + (package.empty() ? "." : "." + package + ".") + key;
        if (!keys.insert(fullKey).second)
            fail(source, lineNumber, "duplicate key " + key);

        auto stringField = [&](std::string& target) {
            target = parseString(value, source, lineNumber);
        };
        auto booleanField = [&](bool& target) { target = parseBool(value, source, lineNumber); };
        auto unknown = [&] {
            fail(source, lineNumber, "unknown key " + key + " in [" + section + "]");
        };
        if (section == "system") {
            if (key == "hostname")
                stringField(result.system.hostname);
            else if (key == "init")
                stringField(result.system.init);
            else if (key == "init_sh")
                stringField(result.system.initSh);
            else if (key == "user_sh")
                stringField(result.system.userSh);
            else if (key == "initramfs")
                stringField(result.system.initramfs);
            else
                unknown();
        } else if (section == "repos") {
            if (key == "index")
                stringField(result.repos.index);
            else if (key == "pkgs")
                stringField(result.repos.pkgs);
            else if (key == "local_iso_pkgs")
                stringField(result.repos.localIsoPkgs);
            else if (key == "local_overlay")
                stringField(result.repos.localOverlay);
            else
                unknown();
        } else if (section == "toolchain") {
            if (key == "cc")
                stringField(result.toolchain.cc);
            else if (key == "cxx")
                stringField(result.toolchain.cxx);
            else if (key == "linker")
                stringField(result.toolchain.linker);
            else if (key == "march")
                stringField(result.toolchain.march);
            else if (key == "cflags")
                stringField(result.toolchain.cflags);
            else if (key == "cxxflags")
                stringField(result.toolchain.cxxflags);
            else if (key == "ldflags")
                stringField(result.toolchain.ldflags);
            else if (key == "lto")
                booleanField(result.toolchain.lto);
            else if (key == "jobs")
                result.toolchain.jobs = parseJobs(value, source, lineNumber);
            else
                unknown();
        } else if (section == "kernel") {
            if (key == "source")
                stringField(result.kernel.source);
            else if (key == "version")
                stringField(result.kernel.version);
            else if (key == "config")
                stringField(result.kernel.config);
            else if (key == "localmodconfig")
                booleanField(result.kernel.localmodconfig);
            else if (key == "strip_debug")
                booleanField(result.kernel.stripDebug);
            else
                unknown();
        } else if (section == "flags") {
            if (key != "global")
                unknown();
            result.flags = parseStringArray(value, source, lineNumber);
            checkFlags(result.flags, source, lineNumber);
        } else if (section == "package") {
            auto& override = result.packages[package];
            if (key == "cc")
                override.cc = parseString(value, source, lineNumber);
            else if (key == "cxx")
                override.cxx = parseString(value, source, lineNumber);
            else if (key == "linker")
                override.linker = parseString(value, source, lineNumber);
            else if (key == "cflags")
                override.cflags = parseString(value, source, lineNumber);
            else if (key == "cxxflags")
                override.cxxflags = parseString(value, source, lineNumber);
            else if (key == "ldflags")
                override.ldflags = parseString(value, source, lineNumber);
            else if (key == "lto")
                override.lto = parseBool(value, source, lineNumber);
            else if (key == "flags") {
                override.flags = parseStringArray(value, source, lineNumber);
                checkFlags(*override.flags, source, lineNumber);
            } else if (key == "version")
                override.version = parseString(value, source, lineNumber);
            else
                unknown();
        } else {
            fail(source, lineNumber, "setting outside a section");
        }
    }

    if (result.system.init != "openrc" && result.system.init != "runit" &&
        result.system.init != "s6" && result.system.init != "dinit")
        throw std::runtime_error(std::string(source) + ": unsupported system.init value");
    for (const auto* path : {&result.system.initSh, &result.system.userSh}) {
        if (path->empty() || path->front() != '/')
            throw std::runtime_error(std::string(source) + ": shell paths must be absolute");
    }
    return result;
}

Config load(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        throw std::runtime_error(path + ": cannot open configuration");
    std::ostringstream contents;
    contents << input.rdbuf();
    if (input.bad())
        throw std::runtime_error(path + ": failed while reading configuration");
    return parse(contents.str(), path);
}

std::map<std::string, std::string>
resolveBuildEnvironment(const Config& config, std::string_view packageName,
                        const std::map<std::string, std::string>& packageBuildEnv) {
    ToolchainSettings toolchain = config.toolchain;
    std::vector<std::string> flags = config.flags;
    const auto package = config.packages.find(std::string(packageName));
    if (package != config.packages.end()) {
        const auto& override = package->second;
        if (override.cc)
            toolchain.cc = *override.cc;
        if (override.cxx)
            toolchain.cxx = *override.cxx;
        if (override.linker)
            toolchain.linker = *override.linker;
        if (override.cflags)
            toolchain.cflags = *override.cflags;
        if (override.cxxflags)
            toolchain.cxxflags = *override.cxxflags;
        if (override.ldflags)
            toolchain.ldflags = *override.ldflags;
        if (override.lto)
            toolchain.lto = *override.lto;

        if (override.flags) {
            std::map<std::string, std::size_t> positions;
            for (std::size_t i = 0; i < flags.size(); ++i) {
                const auto key = flags[i].starts_with('-') ? flags[i].substr(1) : flags[i];
                positions[key] = i;
            }
            for (const auto& flag : *override.flags) {
                const auto key = flag.starts_with('-') ? flag.substr(1) : flag;
                const auto existing = positions.find(key);
                if (existing == positions.end()) {
                    positions.emplace(key, flags.size());
                    flags.push_back(flag);
                } else {
                    flags[existing->second] = flag;
                }
            }
        }
    }

    auto addFlag = [](std::string& value, const std::string& flag) {
        if (flag.empty())
            return;
        if (!value.empty())
            value.push_back(' ');
        value += flag;
    };
    if (!toolchain.march.empty()) {
        const std::string march = "-march=" + toolchain.march;
        addFlag(toolchain.cflags, march);
        addFlag(toolchain.cxxflags, march);
    }
    if (toolchain.lto) {
        addFlag(toolchain.cflags, "-flto");
        addFlag(toolchain.cxxflags, "-flto");
        addFlag(toolchain.ldflags, "-flto");
    }

    std::string use;
    for (const auto& flag : flags) {
        if (!use.empty())
            use.push_back(' ');
        use += flag;
    }

    std::map<std::string, std::string> environment = packageBuildEnv;
    environment["CC"] = toolchain.cc;
    environment["CXX"] = toolchain.cxx;
    environment["LD"] = toolchain.linker;
    environment["CFLAGS"] = toolchain.cflags;
    environment["CXXFLAGS"] = toolchain.cxxflags;
    environment["LDFLAGS"] = toolchain.ldflags;
    environment["LTO"] = toolchain.lto ? "1" : "0";
    environment["MAKEFLAGS"] = "-j" + std::to_string(toolchain.jobs);
    environment["USE"] = std::move(use);
    return environment;
}

} // namespace xenz::config
