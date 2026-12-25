// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// One of episodes 4 and 5's made-up games as it's played, a step at a time.

#pragma once

#include "engines/keen/galaxy/console.h"
#include "engines/keen/galaxy/data.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/world.h"
#include "tests/engines/keen/fake_data.h"
#include "tests/engines/keen/played.h"
#include "tests/support/test.h"

#include <filesystem>
#include <memory>
#include <string>

namespace reluva::keen::test {

/** Thrown at the last step that a test wants. */
struct Enough {};

/** The game, with steps of 3 ticks however fast it's run. */
struct PlayedGalaxy {
    explicit PlayedGalaxy(const std::filesystem::path &dir, int episode, const std::filesystem::path &saves = {})
        : console(system, {}, data.audio, [](bool) { return true; }) {
        if (!std::filesystem::exists(dir / ("KEEN" + std::to_string(episode) + "E.EXE")))
            makePlayableGalaxy(dir, episode);
        CHECK(!galaxy::load(dir, episode, data));
        CHECK(!console.start());
        game = std::make_unique<galaxy::Game>(data, console, dir, saves);
        game->seed = 0;
        console.setPace([this] {
            if (++steps > mostSteps)
                throw Enough{};
            return kTicks;
        });
    }

    /** Starts a level; Keen stands at column 5 of the row above the ground. */
    galaxy::World &start(int level) {
        world = std::make_unique<galaxy::World>(*game, game->map(level));
        return *world;
    }

    /** Plays some steps more. */
    galaxy::Leaving play(int count) {
        steps = 0;
        mostSteps = count;
        try {
            return world->play();
        } catch (const Enough &) {
            return galaxy::Leaving::kNot;
        }
    }

    static constexpr int kTicks = 3;
    int mostSteps = 0;
    int steps = 0;
    KeySystem system;
    galaxy::Data data;
    galaxy::Console console;
    std::unique_ptr<galaxy::Game> game;
    std::unique_ptr<galaxy::World> world;
};

} // namespace reluva::keen::test
