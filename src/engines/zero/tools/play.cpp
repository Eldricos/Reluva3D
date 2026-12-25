// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool zero play: plays a mission as the game does, screens and all,
// without a window and as fast as it goes.

#include "common/fs.h"
#include "devtools/tool.h"
#include "engines/zero/swbf/battle_game.h"
#include "engines/zero/swbf/files.h"
#include "engines/zero/tools/blind_renderer.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::zero;

namespace {

using Stage = swbf::BattleGame::Stage;

constexpr float kStep = 1.0f / 30;
constexpr float kLongest = 40 * 60;
constexpr int kRate = 44100;
constexpr const char *kStages[] = {"choosing", "playing", "dead", "over", "stats"};

void press(swbf::BattleGame &game, uint32_t key) {
    for (const EventType type : {EventType::kKeyDown, EventType::kKeyUp}) {
        Event event;
        event.type = type;
        event.key = key;
        game.handle(event);
        game.update(kStep);
    }
}

void hold(swbf::BattleGame &game, uint32_t key) {
    Event event;
    event.type = EventType::kKeyDown;
    event.key = key;
    game.handle(event);
}

// Comes back whenever they can, and runs on till the battle's lists; then leaves them.
bool play(swbf::BattleGame &game, audio::Mixer &mixer) {
    // Heard by nobody, but sounds only end by being mixed.
    std::vector<int16_t> heard(size_t(kRate * kStep) * 2);
    std::array<int, std::size(kStages)> times{};
    int last = -1;
    float time = 0;
    for (; time < kLongest && !game.isLeaving(); time += kStep) {
        const Stage stage = game.stage();
        if (int(stage) != last) {
            last = int(stage);
            ++times[size_t(stage)];
        }
        if (stage == Stage::kChoosing || stage == Stage::kStats)
            press(game, stage == Stage::kStats ? key::kEscape : key::kReturn);
        else if (stage == Stage::kPlaying)
            hold(game, 'w');
        game.update(kStep);
        mixer.mix(heard.data(), int(heard.size() / 2));
    }
    for (const int team : {1, 2})
        std::printf("team %d has %d left\n", team, game.conquest().team(team).reinforcements);
    for (size_t i = 0; i < times.size(); ++i)
        std::printf("%s %d times\n", kStages[i], times[i]);
    std::printf("%d:%02d of battle\n", int(time) / 60, int(time) % 60);
    return game.isLeaving() && times[size_t(Stage::kStats)] == 1;
}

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
    // The one helped shoots much better than the other.
    if (helped == 1 || helped == 2) {
        std::array<int, kTeams> skills{};
        skills.fill(1);
        skills[size_t(helped)] = 20;
        game.setSkills(skills);
    }
    err = shell.start();
    if (!err)
        err = game.start();
    if (err)
        std::fprintf(stderr, "%s\n", err.message.c_str());
    const bool done = !err && play(game, mixer);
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
