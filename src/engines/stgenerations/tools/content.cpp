// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's stgenerations content-check and capture-check: Star Trek:
// Generations under mod profiles of a content system of its own, as the
// launcher starts them, checked with the real game against the content
// system's adapter obligations (docs/common/content-system.md).

#include "common/events.h"
#include "devtools/set_content_check.h"
#include "devtools/tool.h"
#include "engines/registry.h"
#include "engines/stgenerations/formats/resources.h"
#include "engines/stgenerations/stgenerations.h"

#include <cstdio>
#include <memory>

using namespace reluva;
using namespace reluva::stgenerations;

namespace {

// The game in `folder` as the check takes it; false, said why, if there's none.
bool findGame(const std::filesystem::path &folder, const std::string &purpose, GameTarget &out) {
    const MetaEngine *meta = findEngine("stgenerations");
    const auto found = meta ? meta->detect(folder) : std::vector<DetectedGame>{};
    if (found.empty()) {
        std::fprintf(stderr, "No Star Trek: Generations in %s\n", folder.string().c_str());
        return false;
    }
    std::printf("game: %s %s\n", found[0].gameId.c_str(), found[0].description.c_str());
    out = {"Generations (" + purpose + ")", "stgenerations", found[0].gameId, found[0].description, folder, {}, {}, {}};
    return true;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool stgenerations content-check <game folder> [scratch folder]\n");
        return 2;
    }
    const std::filesystem::path folder = argv[2];
    const std::filesystem::path scratch =
        argc == 4 ? std::filesystem::path(argv[3]) : std::filesystem::temp_directory_path() / "reluva-stg-content";
    tool::SetContentGame game;
    game.meta = findEngine("stgenerations");
    if (!findGame(folder, "content check", game.base))
        return 1;
    // The CDs where an import keeps them, in the game's folder.
    game.mount = [folder](const ContentSession *session, const ContentScriptFolders &scripts,
                          std::shared_ptr<const SearchSet> &out) {
        auto resources = std::make_shared<ResourceManager>();
        resources->addSearchPaths(folder, {}, {});
        resources->openArchives();
        if (session)
            if (Error e = resources->mountContent(*session, nullptr, scripts))
                return e;
        out = std::shared_ptr<const SearchSet>(resources, &resources->files());
        return Error::success();
    };
    game.runScripts = [folder](const GameTarget &target, ContentScriptFolders &out, std::vector<std::string> &log) {
        if (!target.content)
            return Error::success();
        return ResourceManager::runContentScripts(
            *target.content, folder, {}, {},
            {scriptLimits(), "stgenerations", target.savePath, target.savePath / ".reluva-cache"}, out, log);
    };
    // The story's sections, a text file a line more doesn't change.
    game.replaceable = [](const std::string &name) { return name == "stellar.dat/design/states.ini"; };
    // The opening movies skipped, then the title and the menu.
    game.keys = {{2000, key::kEscape}, {4000, key::kEscape}, {6000, key::kEscape}};
    game.runMillis = 15000;
    // The captains' menu, the first screen after the movies.
    game.shown = "options.dat/captains.bmp";
    game.showChanged = tool::invertedBitmap;
    return tool::setContentCheck(game, scratch) ? 1 : 0;
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fprintf(
            stderr,
            "usage: reluva-tool stgenerations capture-check <release folder> <changed copy> [scratch folder]\n");
        return 2;
    }
    const std::filesystem::path scratch =
        argc == 5 ? std::filesystem::path(argv[4]) : std::filesystem::temp_directory_path() / "reluva-stg-capture";
    GameTarget base;
    if (!findGame(argv[2], "capture check", base))
        return 1;
    return tool::captureCheck(*findEngine("stgenerations"), base, argv[3], scratch);
}

const tool::Commands kCommands(
    "stgenerations",
    {
        {"content-check", "<game folder> [scratch folder]",
         "the game under mod profiles of a scratch content system, started as the launcher starts them: the files "
         "it reads with an empty profile and a test mod (a member of STELLAR.DAT with a line more, from a "
         "package), a rival's files left out by the profile's choices, a script, against none; runs of the game, "
         "the same screens as without a profile, then with a mod of CAPTAINS.BMP inverted, not after it's shown; "
         "safe mode; the install and mods unchanged after",
         cmdContentCheck},
        {"capture-check", "<release folder> <changed copy> [scratch folder]",
         "a copy of the game changed outside Reluva against a release: what is the same, what is kept as a mod, "
         "the official files still missing; the mod kept, and both folders unchanged after",
         cmdCaptureCheck},
    });

} // namespace
