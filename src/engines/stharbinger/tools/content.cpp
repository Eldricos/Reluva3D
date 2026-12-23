// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's stharbinger content-check and capture-check: Harbinger
// under mod profiles of a content system of its own, as the launcher
// starts them, checked with the real game against the content system's
// adapter obligations (docs/common/content-system.md).

#include "common/events.h"
#include "devtools/set_content_check.h"
#include "devtools/tool.h"
#include "engines/registry.h"
#include "engines/stharbinger/content.h"
#include "engines/stharbinger/detection.h"
#include "engines/stharbinger/formats/resources.h"

#include <cstdio>
#include <memory>

using namespace reluva;
using namespace reluva::stharbinger;

namespace {

// The game in `folder` as the check takes it; false, said why, if there's none.
bool findGame(const std::filesystem::path &folder, const std::string &purpose, GameTarget &out) {
    const MetaEngine *meta = findEngine("stharbinger");
    const auto found = meta ? meta->detect(folder) : std::vector<DetectedGame>{};
    if (found.empty()) {
        std::fprintf(stderr, "No Harbinger in %s\n", folder.string().c_str());
        return false;
    }
    std::printf("game: %s %s\n", found[0].gameId.c_str(), found[0].description.c_str());
    out = {"Harbinger (" + purpose + ")", "stharbinger", found[0].gameId, found[0].description, folder, {}, {}, {}};
    return true;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool stharbinger content-check <game folder> [scratch folder]\n");
        return 2;
    }
    const std::filesystem::path folder = argv[2];
    const std::filesystem::path scratch =
        argc == 4 ? std::filesystem::path(argv[3]) : std::filesystem::temp_directory_path() / "reluva-ds9-content";
    tool::SetContentGame game;
    game.meta = findEngine("stharbinger");
    if (!findGame(folder, "content check", game.base))
        return 1;
    std::vector<std::string> paths;
    for (const GamePart &part : findGameParts(folder))
        paths.push_back(part.folder.string());
    game.mount = [paths](const ContentSession *session, const ContentScriptFolders &scripts,
                         std::shared_ptr<const SearchSet> &out) {
        auto resources = std::make_shared<Resources>();
        for (const std::string &path : paths)
            resources->addGamePath(path);
        if (session)
            if (Error e = resources->mountContent(*session, nullptr, scripts))
                return e;
        out = std::shared_ptr<const SearchSet>(resources, &resources->getSearchSet());
        return Error::success();
    };
    game.runScripts = [paths](const GameTarget &target, ContentScriptFolders &out, std::vector<std::string> &log) {
        if (!target.content)
            return Error::success();
        return Resources::runContentScripts(
            *target.content, paths, {scriptLimits(), "stharbinger", target.savePath, target.savePath / ".reluva-cache"},
            out, log);
    };
    // The linker's scene list, read a line at a time, blank lines skipped.
    game.replaceable = [](const std::string &name) { return name == "ds9.lcc"; };
    // The opening video skipped, then its first scene.
    game.keys = {{2000, key::kEscape}, {4000, key::kEscape}};
    game.runMillis = 15000;
    // The setup screen's colours, VGA's six bits a channel.
    game.shown = "palettes/setup.pal";
    game.showChanged = [](std::string bytes) {
        for (char &c : bytes)
            c = char(uint8_t(c) ^ 0x3f);
        return bytes;
    };
    return tool::setContentCheck(game, scratch) ? 1 : 0;
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fprintf(stderr,
                     "usage: reluva-tool stharbinger capture-check <release folder> <changed copy> [scratch folder]\n");
        return 2;
    }
    const std::filesystem::path scratch =
        argc == 5 ? std::filesystem::path(argv[4]) : std::filesystem::temp_directory_path() / "reluva-ds9-capture";
    GameTarget base;
    if (!findGame(argv[2], "capture check", base))
        return 1;
    return tool::captureCheck(*findEngine("stharbinger"), base, argv[3], scratch);
}

const tool::Commands kCommands(
    "stharbinger",
    {
        {"content-check", "<game folder> [scratch folder]",
         "the game under mod profiles of a scratch content system, started as the launcher starts them: the files "
         "it reads with an empty profile and a test mod (DS9.LCC with a line more, from a package), a rival's "
         "files left out by the profile's choices, a script, against none; runs of the game, the same screens as "
         "without a profile, then with a mod of SETUP.PAL's colours changed, not; safe mode; the install and mods "
         "unchanged after",
         cmdContentCheck},
        {"capture-check", "<release folder> <changed copy> [scratch folder]",
         "a copy of the game changed outside Reluva against a release: what is the same, what is kept as a mod, "
         "the official files still missing; the mod kept, and both folders unchanged after",
         cmdCaptureCheck},
    });

} // namespace
