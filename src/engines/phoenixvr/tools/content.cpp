// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's phoenixvr content-check and capture-check: The Mystery of
// the Mummy under mod profiles of a content system of its own, as the
// launcher starts them, checked with the real game against the content
// system's adapter obligations (docs/common/content-system.md): its files
// as Folder finds them, and a run of the game.

#include "common/fs.h"
#include "common/stream.h"
#include "devtools/folder_content_check.h"
#include "devtools/set_content_check.h"
#include "devtools/tool.h"
#include "engines/phoenixvr/content.h"
#include "engines/phoenixvr/game/game.h"
#include "engines/registry.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

namespace stdfs = std::filesystem;

bool findGame(const stdfs::path &folder, const std::string &purpose, GameTarget &out) {
    const MetaEngine *meta = findEngine("phoenixvr");
    const auto found = meta ? meta->detect(folder) : std::vector<DetectedGame>{};
    if (found.empty()) {
        std::fprintf(stderr, "No Mystery of the Mummy in %s\n", folder.string().c_str());
        return false;
    }
    std::printf("the game: %s\n", found[0].description.c_str());
    out = {"The Mystery of the Mummy (" + purpose + ")",
           "phoenixvr",
           found[0].gameId,
           found[0].description,
           folder,
           {},
           {},
           {}};
    return true;
}

// The files the game reads as its main menu opens, each once, in order:
// the menu's script and panorama, the panels, the fonts and the frame.
std::vector<stdfs::path> menuFiles(const GameTarget &target, const ContentFolderStart &content, uint64_t frames) {
    std::vector<stdfs::path> out;
    const Folder files(target.path, content.layers);
    files.watch([&](const stdfs::path &found) {
        if (std::find(out.begin(), out.end(), found) == out.end())
            out.push_back(found);
    });
    Game game;
    if (game.start(files, "", "Script.lst"))
        return out;
    for (uint64_t n = 0; n < frames && !game.ended(); n++)
        game.step(false);
    return out;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fputs("usage: reluva-tool phoenixvr content-check <game folder> [scratch folder]\n", stderr);
        return 2;
    }
    const stdfs::path scratch =
        argc == 4 ? stdfs::path(argv[3]) : stdfs::temp_directory_path() / "reluva-phoenixvr-content";
    tool::FolderContentGame game;
    game.meta = findEngine("phoenixvr");
    if (!findGame(argv[2], "content check", game.base))
        return 1;
    // Nothing of the game's runs, so it has no patches.
    game.start = [](const GameTarget &target, ContentFolderStart &content, std::vector<std::string> &log) {
        return startContent(target, content.layers, nullptr, &log);
    };
    // Each name from the game's folder, as Folder finds it.
    game.find = [](const GameTarget &target, const ContentFolderStart &content, const std::set<std::string> &names) {
        std::map<std::string, stdfs::path> out;
        const Folder files(target.path, content.layers);
        for (const std::string &name : names)
            if (const auto file = files.find(name))
                out.emplace(name, *file);
        return out;
    };
    // What the main menu reads; and the game as the launcher starts it,
    // through its logos.
    game.run = [meta = game.meta](const GameTarget &target, const ContentFolderStart &content, uint64_t frames) {
        tool::FolderRun out;
        out.opened = menuFiles(target, content, frames);
        std::string screens;
        const Error e = tool::runHeadless(*meta, target, {}, frames * 1000 / 60, 0, &screens);
        std::printf("  ran: %s; screens: %s\n", e ? e.message.c_str() : "ok", screens.c_str());
        out.passed = !e;
        return out;
    };
    // Two pictures the main menu reads from the data folder.
    game.copies = [release = game.base.path](const std::vector<std::string> &read, tool::FolderCopies &out) {
        std::vector<std::string> data;
        for (const std::string &name : read)
            if (name.starts_with("data/") && name.ends_with(".tga"))
                data.push_back(name);
        if (data.size() < 2)
            return Error::fail("The main menu reads fewer than two pictures in data/");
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
        std::fputs("usage: reluva-tool phoenixvr capture-check <release folder> <changed copy> [scratch folder]\n",
                   stderr);
        return 2;
    }
    const stdfs::path scratch =
        argc == 5 ? stdfs::path(argv[4]) : stdfs::temp_directory_path() / "reluva-phoenixvr-capture";
    GameTarget base;
    if (!findGame(argv[2], "capture check", base))
        return 1;
    return tool::captureCheck(*findEngine("phoenixvr"), base, argv[3], scratch);
}

const tool::Commands kCommands(
    "phoenixvr",
    {
        {"content-check", "<game folder> [scratch folder]",
         "the game under mod profiles of a scratch content system, started as the launcher starts them: the files "
         "it takes with an empty profile and a test mod (a copy of a picture and a script) against none, a rival's "
         "file taken from the release, the main menu opened and the game run through its logos, safe mode, and the "
         "game's folder and mods unchanged after",
         cmdContentCheck},
        {"capture-check", "<release folder> <changed copy> [scratch folder]",
         "a copy of the game changed outside Reluva against a release: what is the same, what is kept as a mod, "
         "the official files still missing and the programs left out; the mod kept, and both folders unchanged "
         "after",
         cmdCaptureCheck},
    });

} // namespace
