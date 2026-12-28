// Copyright (C) 2026 Xyragen
// Proprietary Software
// All Rights Reserved.
//
// Use of this software is permitted only as authorized
// under an applicable license agreement.
//
// Unauthorized copying, modification, or redistribution
// of the source code is prohibited.

#include "packageConfig.hpp"

#include <yaml.h>

#include <cctype>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace xenz::pkg {
namespace {

class Document {
  public:
    Document(std::string_view text, std::string_view source) : source_(source) {
        try {
            if (!yaml_parser_initialize(&parser_))
                throw std::runtime_error("cannot initialize YAML parser");
            parserReady_ = true;
            yaml_parser_set_input_string(
                &parser_, reinterpret_cast<const unsigned char*>(text.data()), text.size());
            if (!yaml_parser_load(&parser_, &document_)) {
                const std::string problem = parser_.problem ? parser_.problem : "invalid YAML";
                throw std::runtime_error(std::string(source_) + ":" +
                                         std::to_string(parser_.problem_mark.line + 1) + ": " +
                                         problem);
            }
            documentReady_ = true;
            yaml_node_t* root = yaml_document_get_root_node(&document_);
            if (!root)
                throw std::runtime_error(std::string(source_) + ": empty YAML document");

            yaml_document_t next{};
            if (!yaml_parser_load(&parser_, &next)) {
                const std::string problem =
                    parser_.problem ? parser_.problem : "invalid trailing YAML";
                throw std::runtime_error(std::string(source_) + ":" +
                                         std::to_string(parser_.problem_mark.line + 1) + ": " +
                                         problem);
            }
            const bool hasSecondDocument = yaml_document_get_root_node(&next) != nullptr;
            yaml_document_delete(&next);
            if (hasSecondDocument)
                throw std::runtime_error(std::string(source_) +
                                         ": multiple YAML documents are not supported");
        } catch (...) {
            cleanup();
            throw;
        }
    }

    ~Document() {
        cleanup();
    }

    void cleanup() {
        if (documentReady_)
            yaml_document_delete(&document_);
        if (parserReady_)
            yaml_parser_delete(&parser_);
        documentReady_ = false;
        parserReady_ = false;
    }

    Document(const Document&) = delete;
    Document& operator=(const Document&) = delete;

    yaml_node_t* root() {
        return yaml_document_get_root_node(&document_);
    }
    yaml_node_t* node(int id) {
        return yaml_document_get_node(&document_, id);
    }
    const std::string& source() const {
        return source_;
    }

  private:
    yaml_parser_t parser_{};
    yaml_document_t document_{};
    std::string source_;
    bool parserReady_ = false;
    bool documentReady_ = false;
};

[[noreturn]] void invalid(const Document& document, std::string_view field,
                          std::string_view detail) {
    throw std::runtime_error(document.source() + ": " + std::string(field) + ": " +
                             std::string(detail));
}

std::string scalar(Document& document, yaml_node_t* node, std::string_view field) {
    if (!node || node->type != YAML_SCALAR_NODE)
        invalid(document, field, "expected a scalar");
    if (std::string_view(reinterpret_cast<const char*>(node->tag)) == "tag:yaml.org,2002:null")
        invalid(document, field, "null is not allowed");
    return std::string(reinterpret_cast<const char*>(node->data.scalar.value),
                       node->data.scalar.length);
}

using Mapping = std::map<std::string, yaml_node_t*>;

Mapping mapping(Document& document, yaml_node_t* node, std::string_view field) {
    if (!node || node->type != YAML_MAPPING_NODE)
        invalid(document, field, "expected a mapping");
    Mapping result;
    for (auto* pair = node->data.mapping.pairs.start; pair != node->data.mapping.pairs.top;
         ++pair) {
        const auto key = scalar(document, document.node(pair->key), field);
        if (!result.emplace(key, document.node(pair->value)).second)
            invalid(document, field, "duplicate key " + key);
    }
    return result;
}

void validateWorkDir(const Document& document, const std::string& path) {
    if (path.empty() || path.front() == '/' || path.find('\\') != std::string::npos ||
        path.find('\0') != std::string::npos)
        invalid(document, "build.workdir", "must be a safe relative path");
    if (path == ".")
        return;
    std::size_t start = 0;
    while (start <= path.size()) {
        const auto end = path.find('/', start);
        const auto part =
            path.substr(start, end == std::string::npos ? path.size() - start : end - start);
        if (part.empty() || part == "." || part == ".." || part == ".git")
            invalid(document, "build.workdir", "contains an unsafe path segment");
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
}

std::vector<std::string> stringSequence(Document& document, yaml_node_t* node,
                                        std::string_view field) {
    if (!node || node->type != YAML_SEQUENCE_NODE)
        invalid(document, field, "expected a sequence");
    std::vector<std::string> result;
    for (auto* item = node->data.sequence.items.start; item != node->data.sequence.items.top;
         ++item) {
        const auto command = scalar(document, document.node(*item), field);
        if (command.empty())
            invalid(document, field, "entries cannot be empty");
        result.push_back(command);
    }
    return result;
}

PackageBuildSettings parseBuildMapping(Document& document, yaml_node_t* node,
                                       std::string_view prefix, bool ignoreOtherKeys = false) {
    const auto values = mapping(document, node, prefix);
    for (const auto& [key, ignored] : values) {
        (void)ignored;
        if (!ignoreOtherKeys && key != "env" && key != "workdir" && key != "steps" &&
            key != "commands" && key != "install_steps" && key != "install_commands")
            invalid(document, prefix, "unknown key " + key);
    }
    PackageBuildSettings result;
    const auto env = values.find("env");
    if (env != values.end()) {
        const auto entries = mapping(document, env->second, std::string(prefix) + ".env");
        for (const auto& [key, value] : entries) {
            const auto isAsciiLetter = [](unsigned char c) {
                return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
            };
            if (key.empty() ||
                !(isAsciiLetter(static_cast<unsigned char>(key.front())) || key.front() == '_'))
                invalid(document, std::string(prefix) + ".env",
                        "invalid environment variable name " + key);
            for (const char c : key) {
                const auto byte = static_cast<unsigned char>(c);
                if (!(isAsciiLetter(byte) || (byte >= '0' && byte <= '9') || c == '_'))
                    invalid(document, std::string(prefix) + ".env",
                            "invalid environment variable name " + key);
            }
            result.env.emplace(key, scalar(document, value, std::string(prefix) + ".env." + key));
        }
    }
    if (const auto workDir = values.find("workdir"); workDir != values.end()) {
        result.workDir = scalar(document, workDir->second, std::string(prefix) + ".workdir");
        validateWorkDir(document, result.workDir);
    }
    if (values.contains("steps") && values.contains("commands"))
        invalid(document, prefix, "steps and commands cannot both be present");
    if (values.contains("install_steps") && values.contains("install_commands"))
        invalid(document, prefix, "install_steps and install_commands cannot both be present");
    const auto steps = values.contains("steps") ? values.find("steps") : values.find("commands");
    if (steps != values.end())
        result.steps = stringSequence(document, steps->second, std::string(prefix) + ".steps");
    const auto install = values.contains("install_steps") ? values.find("install_steps")
                                                          : values.find("install_commands");
    if (install != values.end())
        result.installSteps =
            stringSequence(document, install->second, std::string(prefix) + ".install_steps");
    return result;
}

} // namespace

PackageBuildSettings parsePackageBuildConfig(std::string_view yaml, std::string_view source) {
    Document document(yaml, source);
    const auto root = mapping(document, document.root(), "pkg_config");
    const auto build = root.find("build");
    const bool hasFlatBuild = root.contains("env") || root.contains("workdir") ||
                              root.contains("steps") || root.contains("commands") ||
                              root.contains("install_steps") || root.contains("install_commands");
    if (build != root.end() && hasFlatBuild)
        invalid(document, "pkg_config", "build section and flat build keys cannot be mixed");
    if (build != root.end())
        return parseBuildMapping(document, build->second, "build");
    return parseBuildMapping(document, document.root(), "pkg_config", true);
}

PackageBuildSettings loadPackageBuildConfig(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        throw std::runtime_error(path + ": cannot open package configuration");
    std::ostringstream contents;
    contents << input.rdbuf();
    if (input.bad())
        throw std::runtime_error(path + ": failed while reading package configuration");
    return parsePackageBuildConfig(contents.str(), path);
}

} // namespace xenz::pkg
