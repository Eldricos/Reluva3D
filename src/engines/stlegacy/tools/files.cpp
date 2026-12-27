// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Trek: Legacy commands for a game's files. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h); add a
// file to reluva_add_engine_tools in the engine's CMakeLists.txt.

#include "common/fs.h"
#include "common/verify.h"
#include "devtools/tool.h"
#include "common/md5.h"
#include "engines/stlegacy/detection.h"
#include "engines/stlegacy/patches.h"
#include "engines/stlegacy/release_files.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;

// Every file in a game's folder, with its size: where to start.
int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool stlegacy files <game folder>\n");
        return 2;
    }
    std::error_code ec;
    const std::filesystem::path root = argv[2];
    for (const auto &entry : std::filesystem::recursive_directory_iterator(root, ec))
        if (entry.is_regular_file())
            std::printf("%12llu  %s\n", static_cast<unsigned long long>(entry.file_size()),
                        entry.path().lexically_relative(root).generic_string().c_str());
    if (ec) {
        std::fprintf(stderr, "%s: %s\n", argv[2], ec.message().c_str());
        return 1;
    }
    return 0;
}

// Every file in a game's folder, by path, with its size and MD5, then how
// many and their bytes: to compare an import with the install, the folder's
// own names never printed but as they are in the game.
int cmdHashes(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool stlegacy hashes <game folder>\n");
        return 2;
    }
    std::error_code ec;
    const std::filesystem::path root = argv[2];
    std::vector<std::pair<std::string, std::filesystem::path>> files;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(root, ec))
        if (entry.is_regular_file())
            files.emplace_back(entry.path().lexically_relative(root).generic_string(), entry.path());
    if (ec) {
        std::fprintf(stderr, "%s: %s\n", argv[2], ec.message().c_str());
        return 1;
    }
    std::stable_sort(files.begin(), files.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    uint64_t bytes = 0;
    for (const auto &[name, path] : files) {
        const uint64_t size = std::filesystem::file_size(path, ec);
        const std::optional<std::string> md5 = reluva::fs::md5File(path, UINT64_MAX);
        if (ec || !md5) {
            std::fprintf(stderr, "%s: couldn't be read\n", name.c_str());
            return 1;
        }
        bytes += size;
        std::printf("%s %12llu  %s\n", md5->c_str(), static_cast<unsigned long long>(size), name.c_str());
    }
    std::printf("hashes: %zu files, %llu bytes\n", files.size(), static_cast<unsigned long long>(bytes));
    return 0;
}

// Verify Game Files as the launcher runs it, by the release tables built
// in: what's wrong, or how many files were looked at.
int cmdVerify(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool stlegacy verify <game folder>\n");
        return 2;
    }
    const std::filesystem::path dir = argv[2];
    if (reluva::Error e = reluva::stlegacy::verifyGame(dir, reluva::stlegacy::releaseFiles())) {
        std::printf("%s\n", e.message.c_str());
        return 1;
    }
    const std::string version = reluva::stlegacy::knownVersion(reluva::folderLookup(dir));
    for (const reluva::stlegacy::ReleaseFiles &r : reluva::stlegacy::releaseFiles())
        if (r.version == version) {
            std::printf("English %s: %zu files checked, all as they should be\n", version.c_str(), r.files.size());
            return 0;
        }
    std::printf("an unknown release: the files checked are as they should be\n");
    return 0;
}

// A patch's files as Reluva takes them out of it: each one's path, size and
// MD5, and whether its setup's MsiFileHash has that MD5.
int cmdPatch(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool stlegacy patch <patch>\n");
        return 2;
    }
    reluva::stlegacy::Patch patch;
    if (reluva::Error e = reluva::stlegacy::readPatch(argv[2], patch)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    uint64_t bytes = 0;
    for (const reluva::stlegacy::Patch::File &f : patch.files) {
        reluva::Md5 md5;
        md5.update(f.contents->data(), f.contents->size());
        bytes += f.contents->size();
        std::printf("%s %12zu %-8s %s\n", md5.hexDigest().c_str(), f.contents->size(), f.md5 ? "hashed" : "version",
                    f.path.c_str());
    }
    std::printf("patch %s: %zu files, %llu bytes\n", patch.version.c_str(), patch.files.size(),
                static_cast<unsigned long long>(bytes));
    return 0;
}

// The release table (src/engines/stlegacy/data/release-files.txt) from a
// folder of each release, each checked against the MsiFileHash tables of
// the setups given after "-check": the DVD's database, and the patches.
int cmdReleaseFiles(int argc, char **argv) {
    std::vector<std::pair<std::string, std::filesystem::path>> releases;
    std::vector<std::filesystem::path> checks;
    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-check" && i + 1 < argc)
            checks.emplace_back(argv[++i]);
        else if (const size_t eq = arg.find('='); eq != std::string::npos)
            releases.emplace_back(arg.substr(0, eq), arg.substr(eq + 1));
        else
            releases.clear(), i = argc;
    }
    if (releases.empty()) {
        std::fprintf(stderr,
                     "usage: reluva-tool stlegacy release-files <version>=<game folder>... [-check <setup>]...\n");
        return 2;
    }
    std::string text;
    if (reluva::Error e = reluva::stlegacy::releaseFilesText(releases, text)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    std::vector<reluva::stlegacy::ReleaseFiles> parsed;
    if (reluva::Error e = reluva::stlegacy::parseReleaseFiles(text, parsed)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    for (const std::filesystem::path &setup : checks) {
        std::string version;
        std::vector<std::pair<std::string, std::array<uint8_t, 16>>> hashes;
        if (reluva::Error e = reluva::stlegacy::setupHashes(setup, version, hashes)) {
            std::fprintf(stderr, "%s: %s\n", setup.string().c_str(), e.message.c_str());
            return 1;
        }
        const auto release =
            std::find_if(parsed.begin(), parsed.end(), [&](const auto &r) { return r.version == version; });
        if (release == parsed.end()) {
            std::fprintf(stderr, "%s: no folder of %s was given\n", setup.string().c_str(), version.c_str());
            return 1;
        }
        size_t same = 0;
        for (const auto &[path, md5] : hashes) {
            const uint32_t key = reluva::stlegacy::pathKey(path);
            const uint32_t contents = uint32_t(md5[0]) << 24 | uint32_t(md5[1]) << 16 | uint32_t(md5[2]) << 8 | md5[3];
            const size_t slash = path.rfind('/');
            const std::string folder = reluva::fs::toLower(slash == std::string::npos ? "" : path.substr(0, slash));
            const auto f = std::find_if(release->files.begin(), release->files.end(), [&](const auto &g) {
                return g.path == key && reluva::fs::toLower(release->folders[g.folder]) == folder;
            });
            if (f == release->files.end() || f->contents != contents) {
                std::fprintf(stderr, "%s: %s isn't in %s's folder as its setup's hash has it\n", setup.string().c_str(),
                             path.c_str(), version.c_str());
                return 1;
            }
            ++same;
        }
        std::fprintf(stderr, "%s: %s, %zu files' hashes as the folder has them\n", setup.string().c_str(),
                     version.c_str(), same);
    }
    std::fputs(text.c_str(), stdout);
    for (const reluva::stlegacy::ReleaseFiles &r : parsed)
        std::fprintf(stderr, "%s: %zu files in %zu folders\n", r.version.c_str(), r.files.size(), r.folders.size());
    return 0;
}

const Commands kCommands(
    "stlegacy",
    {
        {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
        {"hashes", "<game folder>", "list every file in a game's folder, by path, with its size and MD5", cmdHashes},
        {"verify", "<game folder>", "Verify Game Files: every file of the release, by the tables built in", cmdVerify},
        {"patch", "<patch>", "list an official patch's files as they're taken out of it, with their MD5s", cmdPatch},
        {"release-files", "<version>=<game folder>... [-check <setup>]...",
         "make the release table for Verify Game Files, checked against the setups' own hashes", cmdReleaseFiles},
    });

} // namespace
