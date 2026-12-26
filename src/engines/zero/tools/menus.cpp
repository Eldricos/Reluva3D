// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool zero menus: walks the menus without a window, by the game's
// own scripts, and plays the battles they lead to.

#include "common/fs.h"
#include "devtools/tool.h"
#include "engines/zero/swbf/files.h"
#include "engines/zero/swbf/game.h"
#include "engines/zero/tools/blind_renderer.h"
#include "engines/zero/tools/menu_walk.h"

#include <cstdio>
#include <set>
#include <string>

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::zero;

namespace {

constexpr int kRate = 44100;

int cmdMenus(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool zero menus <game folder> <save folder> [step ...]\n"
                             "a step: enter esc up down left right space back, x,y (a click), =text, seconds,\n"
                             "~screen (waits for it), !code (a script), ? (lists the texts shown),\n"
                             "win lose leave (the last key or click again until a battle, and through that),\n"
                             "win:step/step (those, in turn, until then),\n"
                             "*seed (many by chance, to find errors)\n");
        return 2;
    }
    const auto dir = fs::findDirectory(argv[2], swbf::kDataFolder);
    Catalog catalog;
    Error err = dir ? catalog.open(*dir) : Error::fail(std::string("No ") + swbf::kDataFolder + " in " + argv[2]);
    BlindRenderer renderer;
    audio::Mixer mixer(kRate);
    swbf::Game game(renderer, mixer, catalog, 1);
    if (!err)
        err = game.start(swbf::ShellState(*dir, argv[3]));
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    bool ok = true;
    tools::MenuWalk walk(game, mixer);
    walk.frame();
    for (int i = 4; i < argc && ok; ++i) {
        ok = walk.step(argv[i]);
        std::printf("%s: %s\n", argv[i], walk.shown().c_str());
        std::fflush(stdout);
    }
    for (const swbf::Mission &mission : game.shell().missions())
        if (game.shell().isEntering())
            std::printf("to play: %s\n", mission.map.c_str());
    const std::set<std::string> problems = walk.problems();
    for (const std::string &problem : problems)
        std::printf("problem: %s\n", problem.c_str());
    return ok && problems.empty() ? 0 : 1;
}

const Commands kCommands("zero", {{"menus", "<game folder> <save folder> [step ...]",
                                   "walk the menus without a window, by the game's own scripts", cmdMenus}});

} // namespace
