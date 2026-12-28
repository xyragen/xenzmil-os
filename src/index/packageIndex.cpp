// Copyright (C) 2026 Xyragen
// Proprietary Software
// All Rights Reserved.
//
// Use of this software is permitted only as authorized
// under an applicable license agreement.
//
// Unauthorized copying, modification, or redistribution
// of the source code is prohibited.

#include "packageIndex.hpp"

#include <yaml.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>

namespace xenz::index {
namespace {

class YamlDocument {
  public:
    YamlDocument(std::string_view input, const std::string& path) : path_(path) {
        if (!yaml_parser_initialize(&parser_))
            throw std::runtime_error("cannot initialize YAML parser");
        parserReady_ = true;
        yaml_parser_set_input_string(&parser_, reinterpret_cast<const unsigned char*>(input.data()),
                                     input.size());
        if (!yaml_parser_load(&parser_, &document_)) {
            const std::string reason = parser_.problem ? parser_.problem : "invalid YAML";
            cleanup();
            throw std::runtime_error(path_ + ":" + std::to_string(parser_.problem_mark.line + 1) +
                                     ": " + reason);
        }
        documentReady_ = true;
        if (!yaml_document_get_root_node(&document_)) {
            cleanup();
            throw std::runtime_error(path_ + ": empty index document");
        }
        yaml_document_t next{};
        if (!yaml_parser_load(&parser_, &next)) {
            const std::string reason = parser_.problem ? parser_.problem : "invalid trailing YAML";
            cleanup();
            throw std::runtime_error(path_ + ":" + std::to_string(parser_.problem_mark.line + 1) +
                                     ": " + reason);
        }
        const bool hasSecondDocument = yaml_document_get_root_node(&next) != nullptr;
        yaml_document_delete(&next);
        if (hasSecondDocument) {
            cleanup();
            throw std::runtime_error(path_ + ": multiple YAML documents are not supported");
        }
    }

    ~YamlDocument() {
        cleanup();
    }

    YamlDocument(const YamlDocument&) = delete;
    YamlDocument& operator=(const YamlDocument&) = delete;

    yaml_node_t* root() {
        return yaml_document_get_root_node(&document_);
    }
    yaml_node_t* node(int id) {
        return yaml_document_get_node(&document_, id);
    }

    [[noreturn]] void fail(std::string_view field, std::string_view reason) const {
        throw std::runtime_error(path_ + ": " + std::string(field) + ": " + std::string(reason));
    }

  private:
    void cleanup() {
        if (documentReady_)
            yaml_document_delete(&document_);
        if (parserReady_)
            yaml_parser_delete(&parser_);
        documentReady_ = false;
        parserReady_ = false;
    }

    yaml_parser_t parser_{};
    yaml_document_t document_{};
    std::string path_;
    bool parserReady_ = false;
    bool documentReady_ = false;
};

using Mapping = std::map<std::string, yaml_node_t*>;

std::string scalar(YamlDocument& document, yaml_node_t* node, std::string_view field) {
    if (!node || node->type != YAML_SCALAR_NODE)
        document.fail(field, "expected a scalar");
    if (std::string_view(reinterpret_cast<const char*>(node->tag)) == "tag:yaml.org,2002:null")
        document.fail(field, "null is not allowed");
    return std::string(reinterpret_cast<const char*>(node->data.scalar.value),
                       node->data.scalar.length);
}

Mapping mapping(YamlDocument& document, yaml_node_t* node, std::string_view field) {
    if (!node || node->type != YAML_MAPPING_NODE)
        document.fail(field, "expected a mapping");
    Mapping result;
    for (auto* pair = node->data.mapping.pairs.start; pair != node->data.mapping.pairs.top;
         ++pair) {
        const auto key = scalar(document, document.node(pair->key), field);
        if (!result.emplace(key, document.node(pair->value)).second)
            document.fail(field, "duplicate key " + key);
    }
    return result;
}

bool validName(std::string_view value) {
    if (value.empty())
        return false;
    const auto validTail = [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
               c == '.' || c == '_' || c == '+' || c == '-';
    };
    const unsigned char first = static_cast<unsigned char>(value.front());
    if (!((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z') ||
          (first >= '0' && first <= '9')))
        return false;
    for (const unsigned char c : value) {
        if (!validTail(c))
            return false;
    }
    return true;
}

bool validCommit(std::string_view commit) {
    if (commit.size() != 40)
        return false;
    for (const char c : commit) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
            return false;
    }
    return true;
}

bool validPackageId(std::string_view id) {
    const auto slash = id.find('/');
    return slash != std::string_view::npos && slash != 0 && slash + 1 < id.size() &&
           id.find('/', slash + 1) == std::string_view::npos && validName(id.substr(0, slash)) &&
           validName(id.substr(slash + 1));
}

std::vector<std::string> stringSequence(YamlDocument& document, yaml_node_t* node,
                                        std::string_view field) {
    if (!node || node->type != YAML_SEQUENCE_NODE)
        document.fail(field, "expected a sequence");
    std::vector<std::string> result;
    std::set<std::string> seen;
    for (auto* item = node->data.sequence.items.start; item != node->data.sequence.items.top;
         ++item) {
        const auto value = scalar(document, document.node(*item), field);
        if (!validPackageId(value))
            document.fail(field, "invalid package identifier " + value);
        if (!seen.insert(value).second)
            document.fail(field, "duplicate dependency " + value);
        result.push_back(value);
    }
    return result;
}

std::string lowerAscii(std::string_view value) {
    std::string result(value);
    for (char& c : result) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte >= 'A' && byte <= 'Z')
            c = static_cast<char>(byte + ('a' - 'A'));
    }
    return result;
}

bool contains(std::string_view field, std::string_view query) {
    return lowerAscii(field).find(query) != std::string::npos;
}

} // namespace

PackageIndex loadPackageIndex(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        throw std::runtime_error(path + ": cannot open package index");
    std::ostringstream contents;
    contents << input.rdbuf();
    if (input.bad())
        throw std::runtime_error(path + ": failed while reading package index");

    YamlDocument document(contents.str(), path);
    const auto root = mapping(document, document.root(), "index");
    for (const auto& [key, value] : root) {
        (void)value;
        if (key != "schema" && key != "packages")
            document.fail("index", "unknown key " + key);
    }
    if (!root.contains("schema") || !root.contains("packages"))
        document.fail("index", "schema and packages are required");
    const auto schemaValue = scalar(document, root.at("schema"), "schema");
    if (schemaValue != "1" && schemaValue != "2")
        document.fail("schema", "only schema 1 and 2 are supported");

    yaml_node_t* sequence = root.at("packages");
    if (!sequence || sequence->type != YAML_SEQUENCE_NODE)
        document.fail("packages", "expected a sequence");
    PackageIndex index;
    index.schema = schemaValue == "2" ? 2 : 1;
    std::set<std::string> seen;
    for (auto* item = sequence->data.sequence.items.start;
         item != sequence->data.sequence.items.top; ++item) {
        const auto fields = mapping(document, document.node(*item), "packages[]");
        for (const auto& [key, value] : fields) {
            (void)value;
            if (key != "category" && key != "name" && key != "version" && key != "description" &&
                key != "upstream_commit" && key != "build_dependencies" &&
                key != "runtime_dependencies")
                document.fail("packages[]", "unknown key " + key);
        }
        for (const char* required :
             {"category", "name", "version", "description", "upstream_commit"}) {
            if (!fields.contains(required))
                document.fail("packages[]", std::string("missing ") + required);
        }
        if (index.schema == 2 &&
            (!fields.contains("build_dependencies") || !fields.contains("runtime_dependencies")))
            document.fail("packages[]", "schema 2 requires both dependency lists");
        PackageMetadata metadata{scalar(document, fields.at("category"), "category"),
                                 scalar(document, fields.at("name"), "name"),
                                 scalar(document, fields.at("version"), "version"),
                                 scalar(document, fields.at("description"), "description"),
                                 scalar(document, fields.at("upstream_commit"), "upstream_commit"),
                                 {},
                                 {}};
        if (!validName(metadata.category))
            document.fail("category", "invalid package category");
        if (!validName(metadata.name))
            document.fail("name", "invalid package name");
        if (metadata.version.empty())
            document.fail("version", "cannot be empty");
        if (!validCommit(metadata.upstreamCommit))
            document.fail("upstream_commit", "expected a lowercase 40 digit commit");
        const auto id = metadata.category + "/" + metadata.name;
        if (!seen.insert(id).second)
            document.fail("packages[]", "duplicate package " + id);
        if (fields.contains("build_dependencies"))
            metadata.buildDependencies =
                stringSequence(document, fields.at("build_dependencies"), "build_dependencies");
        if (fields.contains("runtime_dependencies"))
            metadata.runtimeDependencies =
                stringSequence(document, fields.at("runtime_dependencies"), "runtime_dependencies");
        if (std::find(metadata.buildDependencies.begin(), metadata.buildDependencies.end(), id) !=
                metadata.buildDependencies.end() ||
            std::find(metadata.runtimeDependencies.begin(), metadata.runtimeDependencies.end(),
                      id) != metadata.runtimeDependencies.end())
            document.fail("packages[]", "package depends on itself");
        index.packages.push_back(std::move(metadata));
    }
    return index;
}

std::vector<const PackageMetadata*> searchPackages(const PackageIndex& index,
                                                   std::string_view query) {
    const auto normalizedQuery = lowerAscii(query);
    std::vector<const PackageMetadata*> matches;
    for (const auto& package : index.packages) {
        if (normalizedQuery.empty() || contains(package.category, normalizedQuery) ||
            contains(package.name, normalizedQuery) || contains(package.version, normalizedQuery) ||
            contains(package.description, normalizedQuery))
            matches.push_back(&package);
    }
    return matches;
}

} // namespace xenz::index
