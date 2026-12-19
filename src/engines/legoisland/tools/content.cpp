// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's legoisland content-check and capture-check: LEGO Island
// under mod profiles of a content system of its own, as the launcher
// starts them, checked with the real game against the content system's
// adapter obligations (docs/common/content-system.md): its files as its
// program finds them, and a run of the program into its first world.

#include "common/fs.h"
#include "common/stream.h"
#include "devtools/folder_content_check.h"
#include "devtools/tool.h"
#include "engines/legoisland/content.h"
#include "engines/legoisland/host/game_process.h"
#include "engines/registry.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>

using namespace reluva;
using namespace reluva::legoisland;

namespace {

namespace stdfs = std::filesystem;

// The game in `folder` as the check takes it; false, said why, if there's none.
bool findGame(const stdfs::path &folder, const std::string &purpose, GameTarget &out) {
    const MetaEngine *meta = findEngine("legoisland");
    const auto found = meta ? meta->detect(folder) : std::vector<DetectedGame>{};
    if (found.empty()) {
        std::fprintf(stderr, "No LEGO Island in %s\n", folder.string().c_str());
        return false;
    }
    std::printf("the game: %s\n", found[0].description.c_str());
    out = {"LEGO Island (" + purpose + ")", "legoisland", found[0].gameId, found[0].description, folder, {}, {}, {}};
    return true;
}

// The program for `target` as the engine's player sets it up.
void setUp(GameProcess &game, const GameTarget &target, const std::vector<ContentFolderLayer> &layers) {
    game.setSaveFolder(target.savePath);
    game.setLayers(layers);
    if (target.content)
        game.setPatches(target.content->approvedPatches());
}

int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fputs("usage: reluva-tool legoisland content-check <game folder> [scratch folder]\n", stderr);
        return 2;
    }
    const stdfs::path scratch =
        argc == 4 ? stdfs::path(argv[3]) : stdfs::temp_directory_path() / "reluva-legoisland-content";
    tool::FolderContentGame game;
    game.meta = findEngine("legoisland");
    if (!findGame(argv[2], "content check", game.base))
        return 1;
    game.program = "isle.exe";
    game.start = [](const GameTarget &target, std::vector<ContentFolderLayer> &layers, std::vector<std::string> &log) {
        return startContent(target, layers, nullptr, &log);
    };
    game.find = [](const GameTarget &target, const std::vector<ContentFolderLayer> &layers,
                   const std::set<std::string> &names) {
        GameProcess process(target.path, 64);
        setUp(process, target, layers);
        std::map<std::string, stdfs::path> out;
        for (const std::string &name : names) {
            std::string windows = name;
            std::replace(windows.begin(), windows.end(), '/', '\\');
            if (const auto file = process.process().mapPath(GameProcess::kInstallFolder + windows, false))
                out.emplace(name, *file);
        }
        return out;
    };
    game.loadedByte = [](const GameTarget &target, const std::vector<ContentFolderLayer> &layers, uint32_t address,
                         uint8_t &out) {
        GameProcess process(target.path);
        setUp(process, target, layers);
        if (Error e = process.load())
            return e;
        out = process.cpu().read8(address);
        return Error::success();
    };
    game.run = [](const GameTarget &target, const std::vector<ContentFolderLayer> &layers, uint64_t frames) {
        tool::FolderRun out;
        GameProcess process(target.path);
        setUp(process, target, layers);
        process.process().output = [](const std::string &) {};
        std::set<stdfs::path> seen;
        process.process().fileOpened = [&](const std::string &path, bool found) {
            if (!found)
                return;
            if (const auto file = process.process().mapPath(path, false); file && seen.insert(*file).second)
                out.opened.push_back(*file);
        };
        uint64_t shown = 0;
        process.directX().presented = [&](const x86::DirectX::Frame &) {
            if (++shown == frames)
                process.cpu().requestStop();
        };
        process.cpu().setInstructionLimit(20'000'000'000ull);
        uint32_t exitCode = 0;
        if (Error e = process.load(); !e && !(e = process.attach()))
            e = process.run(exitCode);
        out.passed = shown >= frames;
        return out;
    };
    // Two of the worlds' data files it reads first.
    game.copies = [release = game.base.path](const std::vector<std::string> &read, tool::FolderCopies &out) {
        std::vector<std::string> data;
        for (const std::string &name : read)
            if (name.ends_with(".dta"))
                data.push_back(name);
        if (data.size() < 2)
            return Error::fail("The game read fewer than two of its worlds' data files");
        std::vector<uint8_t> bytes;
        const auto file = fs::findFile(release, data[0]);
        if (!file || !readFile(*file, bytes))
            return Error::fail("Can't read " + data[0]);
        out = {data[0], std::string(bytes.begin(), bytes.end()), data[1], data[1]};
        return Error::success();
    };
    return tool::folderContentCheck(game, scratch);
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fputs("usage: reluva-tool legoisland capture-check <release folder> <changed copy> [scratch folder]\n",
                   stderr);
        return 2;
    }
    const stdfs::path scratch =
        argc == 5 ? stdfs::path(argv[4]) : stdfs::temp_directory_path() / "reluva-legoisland-capture";
    GameTarget base;
    if (!findGame(argv[2], "capture check", base))
        return 1;
    return tool::captureCheck(*findEngine("legoisland"), base, argv[3], scratch);
}

const tool::Commands kCommands(
    "legoisland",
    {
        {"content-check", "<game folder> [scratch folder]",
         "the game under mod profiles of a scratch content system, started as the launcher starts them: the files "
         "its program finds with an empty profile and a test mod (a copy of a file it reads, a patch to ISLE.EXE "
         "and a script) against none, a rival's file taken from the release, the program run into its first "
         "world, safe mode, and the game's folder and mods unchanged after",
         cmdContentCheck},
        {"capture-check", "<release folder> <changed copy> [scratch folder]",
         "a copy of the game changed outside Reluva against a release: what is the same, what is kept as a mod, "
         "the official files still missing and the programs and the player's own files left out; the mod kept, "
         "and both folders unchanged after",
         cmdCaptureCheck},
    });

} // namespace
