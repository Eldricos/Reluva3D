// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's newworlds content-check and capture-check: New Worlds
// under mod profiles of a content system of its own, as the launcher
// starts them, checked with the real game against the content system's
// adapter obligations (docs/common/content-system.md): its files as the
// engine finds them, a font of an archive's in a mod read in place of the
// archive's member, and a run of the game.

#include "devtools/folder_content_check.h"
#include "devtools/set_content_check.h"
#include "devtools/tool.h"
#include "engines/newworlds/content.h"
#include "engines/newworlds/formats/paths.h"
#include "engines/newworlds/game_files.h"
#include "engines/newworlds/ui/front_end.h"
#include "engines/newworlds/ui/game_folder.h"
#include "engines/registry.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <memory>
#include <set>

using namespace reluva;
using namespace reluva::newworlds;

namespace {

namespace stdfs = std::filesystem;

// The main menu's font, which the front end reads from fedgui.cat.
constexpr const char *kFontMember = "fnt/fe8pt.fif";

bool findGame(const stdfs::path &folder, const std::string &purpose, GameTarget &out) {
    const MetaEngine *meta = findEngine("newworlds");
    const auto found = meta ? meta->detect(folder) : std::vector<DetectedGame>{};
    if (found.empty()) {
        std::fprintf(stderr, "No New Worlds in %s\n", folder.string().c_str());
        return false;
    }
    std::printf("the game: %s\n", found[0].description.c_str());
    out = {"Star Trek: New Worlds (" + purpose + ")",
           "newworlds",
           found[0].gameId,
           found[0].description,
           folder,
           {},
           {},
           {}};
    return true;
}

// The files the engine reads as it starts, each once, in order, as it
// finds them: the archives, the mission lists, STNW.exe's art and the
// front end's fonts, a mod's members among them.
std::vector<stdfs::path> startFiles(const GameTarget &target, const ContentFolderStart &content) {
    std::vector<stdfs::path> out;
    const auto add = [&](const std::optional<stdfs::path> &found) {
        if (found && std::find(out.begin(), out.end(), *found) == out.end())
            out.push_back(*found);
    };
    GameFiles files(target.path, content.layers);
    files.watch([&](const stdfs::path &found) { add(found); });
    for (const stdfs::path &archive : files.archives())
        add(archive);
    Archives archives;
    if (openArchives(files, archives))
        return out;
    (void)readLevels(files);
    for (const char *name : {"level.dat", "kapla.rse", "STNW.exe", "MEDIA/startrek.wav"})
        add(files.find(name));
    Surface screen;
    screen.create(640, 480, PixelFormat::kRGBA32);
    const FrontEnd front(screen, archives, files, findGameIni(target.path, {}), nullptr);
    (void)front;
    return out;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fputs("usage: reluva-tool newworlds content-check <game folder> [scratch folder]\n", stderr);
        return 2;
    }
    const stdfs::path scratch =
        argc == 4 ? stdfs::path(argv[3]) : stdfs::temp_directory_path() / "reluva-newworlds-content";
    tool::FolderContentGame game;
    game.meta = findEngine("newworlds");
    if (!findGame(argv[2], "content check", game.base))
        return 1;
    // Nothing of the game's runs, so it has no patches.
    game.start = [](const GameTarget &target, ContentFolderStart &content, std::vector<std::string> &log) {
        return startContent(target, content.layers, nullptr, &log);
    };
    // Each name from the game's folder, as the engine finds it.
    game.find = [](const GameTarget &target, const ContentFolderStart &content, const std::set<std::string> &names) {
        std::map<std::string, stdfs::path> out;
        const GameFiles files(target.path, content.layers);
        for (const std::string &name : names)
            if (const auto file = files.find(name))
                out.emplace(name, *file);
        return out;
    };
    // What the engine reads as it starts; and the game as the launcher
    // starts it, past its logos to the main menu.
    game.run = [meta = game.meta](const GameTarget &target, const ContentFolderStart &content, uint64_t frames) {
        tool::FolderRun out;
        out.opened = startFiles(target, content);
        std::string screens;
        const Error e = tool::runHeadless(*meta, target, {}, frames * 1000 / 60, 0, &screens);
        std::printf("  ran: %s; screens: %s\n", e ? e.message.c_str() : "ok", screens.c_str());
        out.passed = !e;
        return out;
    };
    // The main menu's font, a member of fedgui.cat, in the test mod by its
    // name in the archive; and for the rival, which the profile takes from
    // the release, the mission list: a choice names a file of the game's
    // folder, which the archives' members aren't.
    game.copies = [release = game.base.path](const std::vector<std::string> &read, tool::FolderCopies &out) {
        if (std::none_of(read.begin(), read.end(),
                         [](const std::string &n) { return newworlds::fs::toLower(n) == "level.dat"; }))
            return Error::fail("The game reads no level.dat from its folder");
        const GameFiles files(release);
        Archives archives;
        if (Error e = openArchives(files, archives))
            return e;
        for (const auto &cat : archives)
            if (const CatEntry *entry = cat->find(kFontMember)) {
                std::vector<uint8_t> bytes;
                if (Error e = cat->read(*entry, bytes))
                    return e;
                out.copied = kFontMember;
                out.copiedBytes.assign(bytes.begin(), bytes.end());
                break;
            }
        if (out.copied.empty())
            return Error::fail(std::string("No archive has ") + kFontMember);
        const auto levels = files.find("level.dat");
        out.rivalled = newworlds::fs::toUtf8(levels->filename());
        out.rivalChoice = "level.dat";
        return Error::success();
    };
    return tool::folderContentCheck(game, scratch);
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fputs("usage: reluva-tool newworlds capture-check <release folder> <changed copy> [scratch folder]\n",
                   stderr);
        return 2;
    }
    const stdfs::path scratch =
        argc == 5 ? stdfs::path(argv[4]) : stdfs::temp_directory_path() / "reluva-newworlds-capture";
    GameTarget base;
    if (!findGame(argv[2], "capture check", base))
        return 1;
    return tool::captureCheck(*findEngine("newworlds"), base, argv[3], scratch);
}

const tool::Commands kCommands(
    "newworlds",
    {
        {"content-check", "<game folder> [scratch folder]",
         "the game under mod profiles of a scratch content system, started as the launcher starts them: the files "
         "it takes with an empty profile and a test mod (a font of an archive's, by its name in the archive, and a "
         "script) against none, a rival's mission list taken from the release, the front end loaded and the game "
         "run, safe mode, and the game's folder and mods unchanged after",
         cmdContentCheck},
        {"capture-check", "<release folder> <changed copy> [scratch folder]",
         "a copy of the game changed outside Reluva against a release: what is the same, what is kept as a mod, "
         "the official files still missing and the programs left out; the mod kept, and both folders unchanged "
         "after",
         cmdCaptureCheck},
    });

} // namespace
