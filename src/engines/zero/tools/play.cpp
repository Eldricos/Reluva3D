// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool zero play: plays a mission as the game does, screens and all,
// without a window and as fast as it goes.

#include "common/fs.h"
#include "devtools/tool.h"
#include "engines/zero/swbf/battle_game.h"
#include "engines/zero/swbf/files.h"
#include "engines/zero/tools/blind_player.h"
#include "engines/zero/tools/blind_renderer.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::zero;

namespace {

constexpr int kRate = 44100;
constexpr const char *kStages[] = {"choosing", "playing", "dead", "over", "stats"};

int cmdPlay(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool zero play <game folder> <save folder> [mission] [side] "
                             "[team to help] [seed]\n");
        return 2;
    }
    const int helped = argc > 6 ? std::atoi(argv[6]) : 0;
    const auto dir = fs::findDirectory(argv[2], swbf::kDataFolder);
    Catalog catalog;
    Error err = dir ? catalog.open(*dir) : Error::fail(std::string("No ") + swbf::kDataFolder + " in " + argv[2]);
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    BlindRenderer renderer;
    audio::Mixer mixer(kRate);
    swbf::Shell shell(renderer, mixer, catalog, swbf::ShellState(*dir, argv[3]), swbf::Shell::Place::kBattle);
    swbf::Mission mission;
    mission.map = argc > 4 ? argv[4] : "nab1c";
    mission.side = argc > 5 ? std::atoi(argv[5]) : 1;
    swbf::BattleGame game(renderer, catalog, shell, mission, argc > 7 ? uint32_t(std::atoi(argv[7])) : 1);
    // The one helped shoots much better than the other, and mends as it goes.
    if (helped == 1 || helped == 2)
        tools::helpTeam(game, helped);
    err = shell.start();
    if (!err)
        err = game.start();
    if (err)
        std::fprintf(stderr, "%s\n", err.message.c_str());
    bool done = false;
    if (!err) {
        const tools::Played played = tools::playToEnd(game, mixer, helped);
        done = played.done;
        for (const int team : {1, 2})
            std::printf("team %d has %d left\n", team, game.conquest().team(team).reinforcements);
        for (size_t i = 0; i < std::size(kStages); ++i)
            std::printf("%s %d times\n", kStages[i], played.stages[i]);
        std::printf("%d:%02d of battle\n", int(played.seconds) / 60, int(played.seconds) % 60);
    }
    if (done)
        std::printf("%s, as team %d\n", game.isWon() ? "won" : "lost", game.team());
    for (const std::string &problem : shell.problems())
        std::printf("problem: %s\n", problem.c_str());
    const bool asHelped = helped == 0 || game.isWon() == (helped == game.team());
    return done && asHelped && shell.problems().empty() ? 0 : 1;
}

const Commands kCommands("zero", {{"play", "<game folder> <save folder> [mission] [side] [team to help] [seed]",
                                   "play a mission without a window, screens and all", cmdPlay}});

} // namespace
