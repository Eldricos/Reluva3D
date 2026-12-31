// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's botf content-check and capture-check: Birth of the
// Federation under mod profiles of a content system of its own, as the
// launcher starts them, checked with the real game against the content
// system's adapter obligations (docs/common/content-system.md): its files
// as the engine finds them, a picture of stbof.res loose in a mod read in
// place of the archive's, and a run of the game.

#include "common/fs.h"
#include "common/zip.h"
#include "devtools/folder_content_check.h"
#include "devtools/set_content_check.h"
#include "devtools/tool.h"
#include "engines/botf/content.h"
#include "engines/botf/formats/lexicon.h"
#include "engines/botf/game_files.h"
#include "engines/botf/ui/assets.h"
#include "engines/botf/ui/main_menu.h"
#include "engines/registry.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <memory>
#include <set>

using namespace reluva;
using namespace reluva::botf;

namespace {

namespace stdfs = std::filesystem;

// stbof.res, telling each name read from it.
class TellingArchive : public Archive {
public:
    TellingArchive(const Archive &archive, std::vector<std::string> &read) : _archive(archive), _read(read) {}
    std::vector<std::string> list() const override { return _archive.list(); }
    bool has(std::string_view name) const override { return _archive.has(name); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        if (std::find(_read.begin(), _read.end(), name) == _read.end())
            _read.emplace_back(name);
        return _archive.read(name, out);
    }
    std::string describe() const override { return _archive.describe(); }

private:
    const Archive &_archive;
    std::vector<std::string> &_read;
};

bool findGame(const stdfs::path &folder, const std::string &purpose, GameTarget &out) {
    const MetaEngine *meta = findEngine("botf");
    const auto found = meta ? meta->detect(folder) : std::vector<DetectedGame>{};
    if (found.empty()) {
        std::fprintf(stderr, "No Birth of the Federation in %s\n", folder.string().c_str());
        return false;
    }
    std::printf("the game: %s\n", found[0].description.c_str());
    out = {"Star Trek: Birth of the Federation (" + purpose + ")",
           "botf",
           found[0].gameId,
           found[0].description,
           folder,
           {},
           {},
           {}};
    return true;
}

// The files the engine reads as it starts, each once, in order, as it
// finds them (the main menu's from stbof.res, its sounds and the opening);
// the names it reads from the archive itself in `members`.
std::vector<stdfs::path> startFiles(const GameTarget &target, const ContentFolderStart &content,
                                    std::vector<std::string> &members) {
    std::vector<stdfs::path> out;
    const auto add = [&](const std::optional<stdfs::path> &found) {
        if (found && std::find(out.begin(), out.end(), *found) == out.end())
            out.push_back(*found);
    };
    const GameFiles files(target.path, content.layers);
    const auto stbof = files.find("stbof.res");
    add(stbof);
    ZipArchive zip;
    if (!stbof || zip.open(*stbof))
        return out;
    TellingArchive telling(zip, members);
    StbofArchive archive(telling, files);
    archive.watch([&](const stdfs::path &found) { add(found); });
    std::vector<uint8_t> data;
    Lexicon lexicon;
    if (!archive.read("lexicon.dic", data))
        (void)lexicon.load(data);
    for (const std::string name : {"open.avi", "intro.wav", "sfx.snd", files.speechFile().c_str(), "music.snd"})
        add(files.find(name));
    Assets assets(archive);
    MainMenu menu(assets, lexicon);
    if (!menu.load()) {
        Surface screen;
        screen.create(800, 600, PixelFormat::kRGBA32);
        menu.draw(screen);
    }
    return out;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fputs("usage: reluva-tool botf content-check <game folder> [scratch folder]\n", stderr);
        return 2;
    }
    const stdfs::path scratch = argc == 4 ? stdfs::path(argv[3]) : stdfs::temp_directory_path() / "reluva-botf-content";
    tool::FolderContentGame game;
    game.meta = findEngine("botf");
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
    // starts it. The names the first run reads from stbof.res are kept for
    // the copies.
    auto members = std::make_shared<std::vector<std::string>>();
    game.run = [meta = game.meta, members](const GameTarget &target, const ContentFolderStart &content,
                                           uint64_t frames) {
        tool::FolderRun out;
        std::vector<std::string> read;
        out.opened = startFiles(target, content, read);
        if (members->empty())
            *members = read;
        std::string screens;
        const Error e = tool::runHeadless(*meta, target, {}, frames * 1000 / 60, 0, &screens);
        std::printf("  ran: %s; screens: %s\n", e ? e.message.c_str() : "ok", screens.c_str());
        out.passed = !e;
        return out;
    };
    // The main menu's first picture, from stbof.res, loose in the test mod;
    // and for the rival, which the profile takes from the release, a sound
    // archive the menus read: a choice names a file of the game's folder,
    // which stbof.res's aren't.
    game.copies = [release = game.base.path, members](const std::vector<std::string> &read, tool::FolderCopies &out) {
        std::vector<std::string> pictures;
        for (const std::string &name : *members)
            if (fs::toLower(name).ends_with(".tga"))
                pictures.push_back(name);
        if (pictures.empty())
            return Error::fail("The main menu reads no picture from stbof.res");
        if (std::find(read.begin(), read.end(), "sfx.snd") == read.end())
            return Error::fail("The menus read no sfx.snd from the game's folder");
        const auto stbof = GameFiles(release).find("stbof.res");
        ZipArchive zip;
        std::vector<uint8_t> bytes;
        if (!stbof)
            return Error::fail("No stbof.res in " + release.string());
        if (Error e = zip.open(*stbof); e || (e = zip.read(pictures[0], bytes)))
            return e ? e : Error::fail("Can't read " + pictures[0]);
        out.copied = pictures[0];
        out.copiedBytes.assign(bytes.begin(), bytes.end());
        const auto sfx = fs::findFile(release, "sfx.snd");
        out.rivalled = sfx->filename().string();
        out.rivalChoice = "sfx.snd";
        return Error::success();
    };
    return tool::folderContentCheck(game, scratch);
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fputs("usage: reluva-tool botf capture-check <release folder> <changed copy> [scratch folder]\n", stderr);
        return 2;
    }
    const stdfs::path scratch = argc == 5 ? stdfs::path(argv[4]) : stdfs::temp_directory_path() / "reluva-botf-capture";
    GameTarget base;
    if (!findGame(argv[2], "capture check", base))
        return 1;
    return tool::captureCheck(*findEngine("botf"), base, argv[3], scratch);
}

const tool::Commands kCommands(
    "botf",
    {
        {"content-check", "<game folder> [scratch folder]",
         "the game under mod profiles of a scratch content system, started as the launcher starts them: the files "
         "it takes with an empty profile and a test mod (a picture of stbof.res loose, and a script) against none, "
         "a rival's sound archive taken from the release, the main menu shown and the game run, safe mode, and the "
         "game's folder and mods unchanged after",
         cmdContentCheck},
        {"capture-check", "<release folder> <changed copy> [scratch folder]",
         "a copy of the game changed outside Reluva against a release: what is the same, what is kept as a mod, "
         "the official files still missing and the programs left out; the mod kept, and both folders unchanged "
         "after",
         cmdCaptureCheck},
    });

} // namespace
