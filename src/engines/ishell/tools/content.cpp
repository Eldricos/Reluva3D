// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's ishell content-check and capture-check: The Crystal Key
// under mod profiles of a content system of its own, as the launcher
// starts them, checked with the real game against the content system's
// adapter obligations (docs/common/content-system.md): its files as the
// runtime finds them, a document loose in a mod read in place of
// MEDIADB's, and a run of the game.

#include "common/fs.h"
#include "devtools/folder_content_check.h"
#include "devtools/set_content_check.h"
#include "devtools/tool.h"
#include "engines/ishell/content.h"
#include "engines/ishell/formats/media_db.h"
#include "engines/ishell/game/runtime.h"
#include "engines/registry.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>

using namespace reluva;
using namespace reluva::ishell;

namespace {

namespace stdfs = std::filesystem;

// The document the title begins with, which a mod may give loose in Content.
constexpr const char *kFirstDocument = "001_Main.k";

class QuietHost : public Host {
public:
    void present(const Surface & /*screen*/) override {}
    double now() override { return _now; }
    void wait(int milliseconds) override { _now += milliseconds; }
    bool leaving() override { return false; }

private:
    double _now = 0;
};

bool findGame(const stdfs::path &folder, const std::string &purpose, GameTarget &out) {
    const MetaEngine *meta = findEngine("ishell");
    const auto found = meta ? meta->detect(folder) : std::vector<DetectedGame>{};
    if (found.empty()) {
        std::fprintf(stderr, "No Crystal Key in %s\n", folder.string().c_str());
        return false;
    }
    std::printf("the game: %s\n", found[0].description.c_str());
    out = {"The Crystal Key (" + purpose + ")", "ishell", found[0].gameId, found[0].description, folder, {}, {}, {}};
    return true;
}

// The files the title reads as it starts, each once, in order: the
// pictures, films and sounds of its first documents.
std::vector<stdfs::path> startFiles(const GameTarget &target, const ContentFolderStart &content, uint64_t frames) {
    std::vector<stdfs::path> out;
    QuietHost host;
    Runtime runtime(host);
    runtime.watch([&](const stdfs::path &found) {
        if (std::find(out.begin(), out.end(), found) == out.end())
            out.push_back(found);
    });
    if (runtime.open(target.path, {}, content.layers))
        return out;
    runtime.start(std::string("Content/") + kFirstDocument);
    for (uint64_t n = 0; n < frames && !runtime.ended(); n++) {
        runtime.idle();
        host.wait(1000 / 60);
    }
    return out;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fputs("usage: reluva-tool ishell content-check <game folder> [scratch folder]\n", stderr);
        return 2;
    }
    const stdfs::path scratch =
        argc == 4 ? stdfs::path(argv[3]) : stdfs::temp_directory_path() / "reluva-ishell-content";
    tool::FolderContentGame game;
    game.meta = findEngine("ishell");
    if (!findGame(argv[2], "content check", game.base))
        return 1;
    // Nothing of the game's runs, so it has no patches.
    game.start = [](const GameTarget &target, ContentFolderStart &content, std::vector<std::string> &log) {
        return startContent(target, content.layers, nullptr, &log);
    };
    // Each name from the game's folder, as the runtime finds it.
    game.find = [](const GameTarget &target, const ContentFolderStart &content, const std::set<std::string> &names) {
        std::map<std::string, stdfs::path> out;
        QuietHost host;
        Runtime runtime(host);
        if (runtime.open(target.path, {}, content.layers))
            return out;
        for (const std::string &name : names)
            if (const auto file = runtime.find(name))
                out.emplace(name, *file);
        return out;
    };
    // What the title reads as it starts; and the game as the launcher
    // starts it.
    game.run = [meta = game.meta](const GameTarget &target, const ContentFolderStart &content, uint64_t frames) {
        tool::FolderRun out;
        out.opened = startFiles(target, content, frames);
        std::string screens;
        const Error e = tool::runHeadless(*meta, target, {}, frames * 1000 / 60, 0, &screens);
        std::printf("  ran: %s; screens: %s\n", e ? e.message.c_str() : "ok", screens.c_str());
        out.passed = !e;
        return out;
    };
    // The first document, from MEDIADB, loose in the test mod; and a file
    // of Content the title reads as it starts for the rival.
    game.copies = [release = game.base.path](const std::vector<std::string> &read, tool::FolderCopies &out) {
        MediaDb db;
        std::string text;
        if (Error e = db.open(release / "Content"))
            return e;
        if (!db.read(kFirstDocument, text))
            return Error::fail(std::string("MEDIADB has no ") + kFirstDocument);
        const auto rival = std::find_if(read.begin(), read.end(), [](const std::string &name) {
            return name.starts_with("content/") && name.find('/', 8) != std::string::npos;
        });
        if (rival == read.end())
            return Error::fail("The title reads no file of Content's folders as it starts");
        const auto file = fs::findFile(release, *rival);
        if (!file)
            return Error::fail("Can't find " + *rival);
        // As the release spells them, so the mod has one folder of each name.
        out.copied = std::string("Content/") + kFirstDocument;
        out.copiedBytes = text;
        out.rivalled = file->lexically_relative(release).generic_string();
        out.rivalChoice = *rival;
        return Error::success();
    };
    return tool::folderContentCheck(game, scratch);
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fputs("usage: reluva-tool ishell capture-check <release folder> <changed copy> [scratch folder]\n",
                   stderr);
        return 2;
    }
    const stdfs::path scratch =
        argc == 5 ? stdfs::path(argv[4]) : stdfs::temp_directory_path() / "reluva-ishell-capture";
    GameTarget base;
    if (!findGame(argv[2], "capture check", base))
        return 1;
    return tool::captureCheck(*findEngine("ishell"), base, argv[3], scratch);
}

const tool::Commands kCommands(
    "ishell",
    {
        {"content-check", "<game folder> [scratch folder]",
         "the game under mod profiles of a scratch content system, started as the launcher starts them: the files "
         "it takes with an empty profile and a test mod (its first document loose, and a script) against none, a "
         "rival's file taken from the release, the title started and the game run, safe mode, and the game's "
         "folder and mods unchanged after",
         cmdContentCheck},
        {"capture-check", "<release folder> <changed copy> [scratch folder]",
         "a copy of the game changed outside Reluva against a release: what is the same, what is kept as a mod, "
         "the official files still missing and the programs left out; the mod kept, and both folders unchanged "
         "after",
         cmdCaptureCheck},
    });

} // namespace
