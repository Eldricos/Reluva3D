// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The adapter obligations (docs/common/content-system.md, Adapter
// obligations) as checks any engine's tests can run on what its content
// adapter mounted. Each gives the problems it found, empty if none, for
// expectNone to report.

#pragma once

#include "common/archive.h"
#include "common/content_official.h"
#include "common/sha256.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::test {

/** Fails the case if `problems` isn't empty, printing each. */
inline bool expectNone(const std::vector<std::string> &problems, const char *what) {
    for (const auto &problem : problems)
        std::fprintf(stderr, "  %s: %s\n", what, problem.c_str());
    if (!problems.empty())
        fail(std::string(what) + ": " + std::to_string(problems.size()) + " problem(s)");
    return problems.empty();
}

/** Every regular file under some roots, by path, with its bytes' SHA-256. */
using FileSnapshot = std::map<std::string, std::string>;

inline FileSnapshot snapshotFiles(const std::vector<std::filesystem::path> &roots) {
    FileSnapshot out;
    for (const auto &root : roots) {
        std::error_code ec;
        if (!std::filesystem::exists(root, ec))
            continue;
        for (std::filesystem::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file(ec))
                continue;
            std::ifstream in(it->path(), std::ios::binary);
            Sha256 hash;
            char buffer[4096];
            while (in.read(buffer, sizeof buffer) || in.gcount() > 0)
                hash.update(buffer, size_t(in.gcount()));
            out[it->path().generic_string()] = hash.hexDigest();
        }
    }
    return out;
}

/** Sources unchanged: every file added, removed or changed since `before`. */
inline std::vector<std::string> checkUnchanged(const FileSnapshot &before, const FileSnapshot &after) {
    std::vector<std::string> problems;
    for (const auto &[path, digest] : before) {
        const auto it = after.find(path);
        if (it == after.end())
            problems.push_back("removed " + path);
        else if (it->second != digest)
            problems.push_back("changed " + path);
    }
    for (const auto &[path, digest] : after)
        if (!before.count(path))
            problems.push_back("added " + path);
    return problems;
}

/** Writes contained: every change since `before` outside the folders the game may write to. */
inline std::vector<std::string> checkChangesWithin(const FileSnapshot &before, const FileSnapshot &after,
                                                   const std::vector<std::filesystem::path> &writable) {
    std::vector<std::string> problems;
    for (auto &problem : checkUnchanged(before, after)) {
        const std::string path = problem.substr(problem.find(' ') + 1);
        const bool allowed = std::any_of(writable.begin(), writable.end(), [&](const auto &root) {
            const std::string prefix = root.generic_string() + "/";
            return path.compare(0, prefix.size(), prefix) == 0;
        });
        if (!allowed)
            problems.push_back(std::move(problem));
    }
    return problems;
}

/**
 * Identical behaviour: the same names, each with the same bytes, in `actual`
 * as in `expected` (the set mounted without RMS).
 */
inline std::vector<std::string> checkSameFiles(const SearchSet &expected, const SearchSet &actual) {
    std::vector<std::string> problems;
    std::set<std::string> want;
    for (const auto &name : expected.list())
        want.insert(normalizeArchiveName(name));
    std::set<std::string> got;
    for (const auto &name : actual.list())
        got.insert(normalizeArchiveName(name));
    for (const auto &name : want)
        if (!got.count(name))
            problems.push_back("missing " + name);
    for (const auto &name : got)
        if (!want.count(name))
            problems.push_back("extra " + name);
    for (const auto &name : want) {
        std::vector<uint8_t> a;
        std::vector<uint8_t> b;
        if (got.count(name) && (expected.read(name, a) || actual.read(name, b) || a != b))
            problems.push_back("different bytes in " + name);
    }
    return problems;
}

/**
 * Coherent enumeration: every listed name once (ignoring case), found by
 * has and find, and read from the archive find names.
 */
inline std::vector<std::string> checkCoherentEnumeration(const SearchSet &set) {
    std::vector<std::string> problems;
    std::set<std::string> seen;
    for (const auto &name : set.list()) {
        if (!seen.insert(normalizeArchiveName(name)).second)
            problems.push_back("listed twice: " + name);
        const Archive *from = set.find(name);
        std::vector<uint8_t> viaSet;
        std::vector<uint8_t> viaArchive;
        if (!set.has(name) || !from)
            problems.push_back("listed but not found: " + name);
        else if (set.read(name, viaSet) || from->read(name, viaArchive) || viaSet != viaArchive)
            problems.push_back("not read from the archive that has it: " + name);
    }
    return problems;
}

/**
 * Disabled content absent: no visible name or file holds `marker`, which
 * the test put only in content that must not be reached (disabled mods,
 * inactive alternatives, folders RMS doesn't use).
 */
inline std::vector<std::string> checkMarkerAbsent(const SearchSet &set, const std::string &marker) {
    std::vector<std::string> problems;
    for (const auto &name : set.list()) {
        if (normalizeArchiveName(name).find(normalizeArchiveName(marker)) != std::string::npos)
            problems.push_back("reachable name " + name);
        std::vector<uint8_t> bytes;
        if (!set.read(name, bytes) &&
            std::search(bytes.begin(), bytes.end(), marker.begin(), marker.end()) != bytes.end())
            problems.push_back("reachable bytes in " + name);
    }
    return problems;
}

/**
 * Executable bytes only through review: every visible name `isCode` picks
 * comes from an archive under one of `trusted` (the game's own folders),
 * or is, byte for byte, code the player agreed to (`approved`, given the
 * name and bytes). A mod's code reaching the game by any other way is a
 * problem.
 */
inline std::vector<std::string>
checkCodeOrigins(const SearchSet &set, const std::function<bool(const std::string &)> &isCode,
                 const std::vector<std::filesystem::path> &trusted,
                 const std::function<bool(const std::string &, const std::vector<uint8_t> &)> &approved = {}) {
    std::vector<std::string> problems;
    for (const auto &name : set.list()) {
        if (!isCode(normalizeArchiveName(name)))
            continue;
        std::vector<uint8_t> bytes;
        if (approved && !set.read(name, bytes) && approved(normalizeArchiveName(name), bytes))
            continue;
        const Archive *from = set.find(name);
        // Resolved, as one folder can be spelled two ways (a short name on Windows).
        std::error_code ec;
        const std::string origin =
            from ? std::filesystem::weakly_canonical(from->describe(), ec).generic_string() : std::string();
        const bool ok = std::any_of(trusted.begin(), trusted.end(), [&](const auto &root) {
            const std::string base = std::filesystem::weakly_canonical(root, ec).generic_string();
            return origin == base || origin.compare(0, base.size() + 1, base + "/") == 0;
        });
        if (!ok)
            problems.push_back(name + " from " + origin);
    }
    return problems;
}

/**
 * Verified official content: each layer a launch used (`used`) is its
 * store's, still checks to the byte against its seal, and has the token
 * the launch's evidence gave it (`tokens`).
 */
inline std::vector<std::string> checkOfficialSealed(const std::filesystem::path &store,
                                                    const std::vector<OfficialContent> &used,
                                                    const std::map<std::string, std::string> &tokens) {
    std::vector<std::string> problems;
    for (const auto &layer : used) {
        if (layer.folder != officialLayerFiles(store, layer.id))
            problems.push_back(layer.id + " isn't the store's");
        OfficialLayerManifest manifest;
        if (Error e = checkOfficialLayer(store, layer.id, OfficialLayerCheck::kHashes, manifest)) {
            problems.push_back(layer.id + ": " + e.message);
            continue;
        }
        const auto token = tokens.find(layer.id);
        if (token == tokens.end() || token->second != officialLayerToken(manifest))
            problems.push_back(layer.id + " isn't the layer its evidence names");
    }
    return problems;
}

} // namespace reluva::test
