// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's id Tech 3 commands for a game's files and paks.

#include "devtools/tool.h"
#include "engines/idtech3/tools/game_folder.h"

#include "common/content_official.h"
#include "common/sha256.h"
#include "common/zip.h"
#include "engines/idtech3/filesystem.h"
#include "engines/idtech3/games.h"
#include "engines/idtech3/pure.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>

namespace {

using namespace reluva::tool;
using namespace reluva::idtech3::tool;

int cmdPk3List(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool idtech3 pk3-list <game folder> [name filter]\n");
        return 2;
    }
    reluva::SearchSet set;
    if (!mountIdTech3(argv[2], set))
        return 1;
    const std::string filter = argc == 4 ? reluva::normalizeArchiveName(argv[3]) : std::string();
    for (const std::string &name : set.list()) {
        if (!filter.empty() && reluva::normalizeArchiveName(name).find(filter) == std::string::npos)
            continue;
        const reluva::Archive *a = set.find(name);
        long long size = -1;
        if (const auto *zip = dynamic_cast<const reluva::ZipArchive *>(a))
            if (const auto *e = zip->entry(name))
                size = e->size;
        std::printf("%10lld  %-60s %s\n", size, name.c_str(),
                    std::filesystem::path(a->describe()).filename().string().c_str());
    }
    return 0;
}

// Each .pk3's checksum in a game folder, as id Tech 3 games tell them
// apart (and the pure check's, with a feed if given).
int cmdPk3Sums(int argc, char **argv) {
    namespace q3 = reluva::idtech3;
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool idtech3 pk3-sums <game folder> [feed]\n");
        return 1;
    }
    reluva::SearchSet set;
    if (!mountIdTech3(argv[2], set))
        return 1;
    const bool withFeed = argc >= 4;
    const auto feed = int32_t(withFeed ? std::strtoll(argv[3], nullptr, 10) : 0);
    for (const reluva::Archive *a : set.archives())
        if (const auto *pak = dynamic_cast<const reluva::ZipArchive *>(a)) {
            std::printf("%s: %u", pak->describe().c_str(), uint32_t(q3::pakChecksum(*pak)));
            if (withFeed)
                std::printf(" (pure %d)", q3::pakChecksum(*pak, feed));
            std::printf("\n");
        }
    if (withFeed)
        std::printf("%s\n", q3::pureCommand(set, feed, "").c_str());
    return 0;
}

int cmdFileShow(int argc, char **argv) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool idtech3 file-show <game folder> <path>\n");
        return 2;
    }
    reluva::SearchSet set;
    if (!mountIdTech3(argv[2], set))
        return 1;
    Bytes data;
    if (reluva::Error err = set.read(argv[3], data)) {
        std::fprintf(stderr, "%s: %s\n", argv[3], err.message.c_str());
        return 1;
    }
    std::fwrite(data.data(), 1, data.size(), stdout);
    if (!data.empty() && data.back() != '\n')
        std::printf("\n");
    return 0;
}

std::string sha256File(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    reluva::Sha256 hash;
    std::vector<char> chunk(1 << 20);
    while (in.read(chunk.data(), static_cast<std::streamsize>(chunk.size())) || in.gcount() > 0)
        hash.update(chunk.data(), static_cast<size_t>(in.gcount()));
    return hash.hexDigest();
}

// What a game plays, to compare before and after its layers leave its
// folder: each visible name's SHA-256, and single player's DLLs'.
using PlayedFiles = std::map<std::string, std::string>;

void playedFiles(const reluva::SearchSet &set, const std::optional<std::filesystem::path> &spDir,
                 const reluva::idtech3::GameInfo &game, PlayedFiles &out) {
    out.clear();
    for (const auto &name : set.list()) {
        std::vector<uint8_t> bytes;
        // One the game can't read (a damaged member) must be as unreadable after.
        if (reluva::Error err = set.read(name, bytes)) {
            std::printf("  can't read %s: %s\n", name.c_str(), err.message.c_str());
            out[reluva::normalizeArchiveName(name)] = "unreadable";
            continue;
        }
        reluva::Sha256 hash;
        hash.update(bytes.data(), bytes.size());
        out[reluva::normalizeArchiveName(name)] = hash.hexDigest();
    }
    if (spDir && !spDir->empty())
        for (const auto &dll : {game.spGameDll, game.spUiDll})
            out["(single player) " + dll] = sha256File(*spDir / dll);
}

int comparePlayed(const PlayedFiles &before, const PlayedFiles &after) {
    int differences = 0;
    for (const auto &[name, digest] : before) {
        const auto it = after.find(name);
        if (it == after.end() || it->second != digest) {
            std::printf("  %s %s\n", it == after.end() ? "missing" : "different", name.c_str());
            ++differences;
        }
    }
    for (const auto &[name, digest] : after)
        if (!before.count(name)) {
            std::printf("  extra %s\n", name.c_str());
            ++differences;
        }
    if (differences)
        std::printf("not the same as before: %d difference(s)\n", differences);
    else
        std::printf("the same files as before: %zu\n", before.size());
    return differences ? 1 : 0;
}

int cmdOfficialLayers(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool idtech3 official-layers <install folder> [store]\n");
        return 2;
    }
    const reluva::idtech3::GameInfo *game = reluva::idtech3::findGame("stvef");
    std::vector<std::string> played;
    auto splits = reluva::idtech3::officialLayersIn(argv[2], *game, true, played);
    if (splits.empty())
        std::printf("no official layers in the folder\n");
    for (const auto &split : splits) {
        std::printf("%s: %s to %s\n", split.plan.id.c_str(), split.plan.sourceRelease.c_str(),
                    split.plan.resultRelease.c_str());
        for (const auto &file : split.files)
            std::printf("  %s %llu %s\n", file.name.c_str(),
                        static_cast<unsigned long long>(std::filesystem::file_size(file.from)),
                        sha256File(file.from).c_str());
        for (const auto &[role, name] : split.plan.executables)
            std::printf("  %s runs %s\n", role.c_str(), name.c_str());
    }
    std::string list;
    for (const auto &id : played)
        list += " " + id;
    std::printf("played:%s\n", list.c_str());
    if (argc != 4 || splits.empty())
        return 0;
    // Played before as the folder is, the Expansion Pack included if there.
    const std::filesystem::path dir = argv[2];
    std::vector<std::string> warnings;
    reluva::SearchSet set;
    PlayedFiles before;
    const bool expansion = std::find(played.begin(), played.end(), reluva::idtech3::kExpansionLayer) != played.end();
    if (reluva::Error err = reluva::idtech3::mountGame(set, dir, {}, game->baseDir, "", warnings)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    playedFiles(set, reluva::idtech3::singlePlayerDir(dir, *game, expansion), *game, before);
    std::vector<reluva::OfficialLayerManifest> stored;
    if (reluva::Error err = reluva::splitOfficialLayers(argv[3], std::move(splits), stored)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::vector<reluva::OfficialContent> layers;
    for (const auto &manifest : stored) {
        std::printf("kept %s: %s\n", manifest.id.c_str(), reluva::officialLayerToken(manifest).c_str());
        if (std::find(played.begin(), played.end(), manifest.id) != played.end())
            layers.push_back(reluva::officialContentFromLayer(argv[3], manifest));
    }
    // And after, from the layers it plays.
    std::optional<std::filesystem::path> spDir;
    PlayedFiles after;
    if (reluva::Error err = reluva::idtech3::mountGame(set, dir, {}, game->baseDir, "", warnings, {}, layers);
        err || reluva::idtech3::officialSinglePlayerDir(layers, dir, *game, spDir)) {
        std::fprintf(stderr, "can't mount the layers\n");
        return 1;
    }
    playedFiles(set, spDir ? *spDir : reluva::idtech3::singlePlayerDir(dir, *game, false), *game, after);
    return comparePlayed(before, after);
}

const Commands kCommands(
    "idtech3",
    {
        {"pk3-list", "<game folder> [name filter]",
         "list the search path's files, with sizes and the archive each comes from", cmdPk3List},
        {"pk3-sums", "<game folder> [feed]",
         "each .pk3's checksum, as id Tech 3 games tell them apart (and the pure check's, with a feed)", cmdPk3Sums},
        {"file-show", "<game folder> <path>", "print a file from the search path (a text file: a config, a script)",
         cmdFileShow},
        {"official-layers", "<install folder> [store]",
         "the official layers an Elite Force folder holds (its 1.2 patch, the Expansion Pack); with a store, "
         "moved out of the folder into it, and what it plays compared before and after",
         cmdOfficialLayers},
    });

} // namespace
