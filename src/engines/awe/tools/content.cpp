// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's awe content-check and capture-check: an AWE game under mod
// profiles of a content system of its own, as the launcher starts them,
// checked with the real game against the content system's adapter
// obligations (docs/common/content-system.md).

#include "common/archive.h"
#include "common/events.h"
#include "devtools/set_content_check.h"
#include "devtools/tool.h"
#include "engines/awe/content.h"
#include "engines/awe/games.h"
#include "engines/registry.h"

#include <cstdio>
#include <memory>

using namespace reluva;
using namespace reluva::awe;

namespace {

namespace stdfs = std::filesystem;

bool findTarget(const stdfs::path &folder, const std::string &purpose, GameTarget &out) {
    const MetaEngine *meta = findEngine("awe");
    const auto found = meta ? meta->detect(folder) : std::vector<DetectedGame>{};
    if (found.empty()) {
        std::fprintf(stderr, "No AWE game in %s\n", folder.string().c_str());
        return false;
    }
    std::printf("game: %s %s\n", found[0].gameId.c_str(), found[0].description.c_str());
    out = {
        found[0].description + " (" + purpose + ")", "awe", found[0].gameId, found[0].description, folder, {}, {}, {}};
    return true;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fputs("usage: reluva-tool awe content-check <game folder> [scratch folder]\n", stderr);
        return 2;
    }
    const stdfs::path scratch = argc == 4 ? stdfs::path(argv[3]) : stdfs::temp_directory_path() / "reluva-awe-content";
    tool::SetContentGame game;
    game.meta = findEngine("awe");
    if (!findTarget(argv[2], "content check", game.base))
        return 1;
    const GameInfo *info = findGame(game.base.gameId);
    const stdfs::path release = game.base.path;
    game.mount = [info, release](const ContentSession *session, const ContentScriptFolders &scripts,
                                 std::shared_ptr<const SearchSet> &out) {
        std::unique_ptr<Archive> files;
        if (Error e = session ? openContentFiles(info, release, *session, scripts, files)
                              : openGameFiles(info, release, files))
            return e;
        auto set = std::make_shared<SearchSet>();
        set->add(std::move(files), 0);
        out = std::move(set);
        return Error::success();
    };
    game.runScripts = [info](const GameTarget &target, ContentScriptFolders &out, std::vector<std::string> &log) {
        if (!target.content)
            return Error::success();
        return runContentScripts(info, target.path, *target.content,
                                 {scriptLimits(), "awe", target.savePath, target.savePath / ".reluva-cache"}, out, log);
    };
    // The acts' table, read a row at a time, a blank one skipped: And Then
    // There Were None's in a table for each chapter (attwn/acts.cpp).
    const std::string table = game.base.gameId == "attwn" ? "text/chapter01.txt" : "text/acts.txt";
    game.replaceable = [table](const std::string &name) { return name == table; };
    // The company's logos and the opening movie skipped, then its first scene.
    game.keys = {{3000, key::kEscape}, {6000, key::kEscape}, {9000, key::kEscape}};
    game.runMillis = 20000;
    return tool::setContentCheck(game, scratch) ? 1 : 0;
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fputs("usage: reluva-tool awe capture-check <release folder> <changed copy> [scratch folder]\n", stderr);
        return 2;
    }
    const stdfs::path scratch = argc == 5 ? stdfs::path(argv[4]) : stdfs::temp_directory_path() / "reluva-awe-capture";
    GameTarget base;
    if (!findTarget(argv[2], "capture check", base))
        return 1;
    return tool::captureCheck(*findEngine("awe"), base, argv[3], scratch);
}

const tool::Commands kCommands(
    "awe",
    {
        {"content-check", "<game folder> [scratch folder]",
         "the game under mod profiles of a scratch content system, started as the launcher starts them: the files "
         "it reads with an empty profile and a test mod (its acts' table, text/acts.txt or text/chapter01.txt, "
         "with a line more, from a package), a "
         "rival's files left out by the profile's choices, a script, against none; runs of the game; safe mode; "
         "the install and mods unchanged after",
         cmdContentCheck},
        {"capture-check", "<release folder> <changed copy> [scratch folder]",
         "a copy of the game changed outside Reluva against a release: what is the same, what is kept as a mod, "
         "the official files still missing and the programs left out; the mod kept, and both folders unchanged "
         "after",
         cmdCaptureCheck},
    });

} // namespace
