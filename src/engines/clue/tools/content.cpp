// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's clue content-check and capture-check: Clue under mod
// profiles of a content system of its own, as the launcher starts them,
// checked with the real game against the content system's adapter
// obligations (docs/common/content-system.md): its files as GameData
// finds them, and a run of the game.

#include "common/fs.h"
#include "common/stream.h"
#include "devtools/folder_content_check.h"
#include "devtools/set_content_check.h"
#include "devtools/tool.h"
#include "engines/clue/content.h"
#include "engines/clue/game_data.h"
#include "engines/registry.h"

#include <cstdio>
#include <map>
#include <set>

using namespace reluva;
using namespace reluva::clue;

namespace {

namespace stdfs = std::filesystem;

bool findGame(const stdfs::path &folder, const std::string &purpose, GameTarget &out) {
    const MetaEngine *meta = findEngine("clue");
    const auto found = meta ? meta->detect(folder) : std::vector<DetectedGame>{};
    if (found.empty()) {
        std::fprintf(stderr, "No Clue in %s\n", folder.string().c_str());
        return false;
    }
    std::printf("the game: %s\n", found[0].description.c_str());
    out = {"Clue (" + purpose + ")", "clue", found[0].gameId, found[0].description, folder, {}, {}, {}};
    return true;
}

Language languageOf(const GameTarget &target) {
    return target.gameId == "clue-uk" ? Language::kUK : Language::kUS;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fputs("usage: reluva-tool clue content-check <game folder> [scratch folder]\n", stderr);
        return 2;
    }
    const stdfs::path scratch = argc == 4 ? stdfs::path(argv[3]) : stdfs::temp_directory_path() / "reluva-clue-content";
    tool::FolderContentGame game;
    game.meta = findEngine("clue");
    if (!findGame(argv[2], "content check", game.base))
        return 1;
    // None of the game's code runs, so there's no program to patch.
    game.start = [](const GameTarget &target, std::vector<ContentFolderLayer> &layers, std::vector<std::string> &log) {
        return startContent(target, layers, nullptr, &log);
    };
    // GameData takes each file by its name alone, from the first folder
    // that has it: a name's file is the one it takes by the name's last part.
    game.find = [](const GameTarget &target, const std::vector<ContentFolderLayer> &layers,
                   const std::set<std::string> &names) {
        std::map<std::string, stdfs::path> out;
        GameData data;
        if (data.open(target.path, languageOf(target), layers))
            return out;
        for (const std::string &name : names)
            if (const stdfs::path *file = data.find(stdfs::path(name).filename().string()))
                out.emplace(name, *file);
        return out;
    };
    // What a run opens is what GameData takes, every file of it; the run
    // itself goes to the game's title and menus.
    game.run = [meta = game.meta](const GameTarget &target, const std::vector<ContentFolderLayer> &layers,
                                  uint64_t frames) {
        tool::FolderRun out;
        GameData data;
        if (data.open(target.path, languageOf(target), layers))
            return out;
        for (const auto &[name, file] : data.files())
            out.opened.push_back(file);
        std::string screens;
        const Error e = tool::runHeadless(*meta, target, {}, frames * 1000 / 60, 0, &screens);
        std::printf("  ran: %s; screens: %s\n", e ? e.message.c_str() : "ok", screens.c_str());
        out.passed = !e;
        return out;
    };
    // Two of the release's resource files, in the folders the game searches.
    game.copies = [release = game.base.path](const std::vector<std::string> &read, tool::FolderCopies &out) {
        std::vector<std::string> data;
        for (const std::string &name : read)
            if (name.ends_with(".res") && name.find('/') != std::string::npos)
                data.push_back(name);
        if (data.size() < 2)
            return Error::fail("The game takes fewer than two resource files in its folders");
        const auto file = fs::findFile(release, data[0]);
        std::vector<uint8_t> bytes;
        if (!file || !readFile(*file, bytes))
            return Error::fail("Can't read " + data[0]);
        // As the release spells it, so the mod has one folder of each name.
        const std::string copied = file->lexically_relative(release).generic_string();
        const std::string rival = fs::findFile(release, data[1])->lexically_relative(release).generic_string();
        out = {copied, std::string(bytes.begin(), bytes.end()), rival, data[1]};
        return Error::success();
    };
    return tool::folderContentCheck(game, scratch);
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fputs("usage: reluva-tool clue capture-check <release folder> <changed copy> [scratch folder]\n", stderr);
        return 2;
    }
    const stdfs::path scratch = argc == 5 ? stdfs::path(argv[4]) : stdfs::temp_directory_path() / "reluva-clue-capture";
    GameTarget base;
    if (!findGame(argv[2], "capture check", base))
        return 1;
    return tool::captureCheck(*findEngine("clue"), base, argv[3], scratch);
}

const tool::Commands kCommands(
    "clue",
    {
        {"content-check", "<game folder> [scratch folder]",
         "the game under mod profiles of a scratch content system, started as the launcher starts them: the files "
         "it takes with an empty profile and a test mod (a copy of a resource file and a script) against none, a "
         "rival's file taken from the release, the game run to its menus, safe mode, and the game's folder and "
         "mods unchanged after",
         cmdContentCheck},
        {"capture-check", "<release folder> <changed copy> [scratch folder]",
         "a copy of the game changed outside Reluva against a release: what is the same, what is kept as a mod, "
         "the official files still missing and the programs left out; the mod kept, and both folders unchanged "
         "after",
         cmdCaptureCheck},
    });

} // namespace
