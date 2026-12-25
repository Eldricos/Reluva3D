// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/game/game.h"

#include "engines/cluemd/detection.h"
#include "engines/cluemd/game/chance.h"
#include "engines/cluemd/game/game_data.h"
#include "engines/cluemd/game/match.h"
#include "engines/cluemd/game/players.h"
#include "engines/cluemd/ui/desk.h"
#include "engines/cluemd/ui/match_screen.h"
#include "engines/cluemd/ui/opening.h"
#include "engines/cluemd/ui/setup_screen.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <map>
#include <random>
#include <span>
#include <string>
#include <system_error>

namespace reluva::cluemd {

namespace {

// Reluva's own, in the game's form.
constexpr const char *kNoComputersYet = "[0][|Reluva's computer players|can't play yet.|Choose only people.][Ok]";

bool hasComputers(const Players &players) {
    return std::ranges::any_of(players, [](const Player &player) {
        return player.kind != PlayerKind::kNeutral && player.kind != PlayerKind::kHuman;
    });
}

Chance startChance(const std::map<std::string, std::string> &settings) {
    const auto setting = [&](const char *key) {
        const auto found = settings.find(key);
        return found == settings.end() ? std::string() : found->second;
    };
    const auto kind = setting(kRandomNumbers) == kOriginalNumbers ? Chance::Kind::kOriginal : Chance::Kind::kReluva;
    uint32_t seed = 0;
    if (const std::string given = setting(kSeed);
        std::from_chars(given.data(), given.data() + given.size(), seed).ec != std::errc())
        seed = std::random_device{}();
    return {kind, kind == Chance::Kind::kOriginal ? seed % 100 : seed};
}

} // namespace

Error play(System &system, const GameTarget &target) {
    GameData data;
    if (Error err = loadGame(target.path, Display::kEga, data))
        return err;
    if (Error err = system.initGraphics(kScreenW, kScreenH, PixelFormat::kCLUT8))
        return err;
    const std::span<const Color> colours = palette(Display::kEga);
    system.setPalette(colours.data(), 0, int(colours.size()));
    system.setWindowTitle(kTitle);
    system.setMouseCursorVisible(false);

    Stage stage(system, data, target.settings);
    showOpening(stage, data.pictures);
    stage.setPointerShown(true);
    Desk desk(stage, data);
    Players players;
    SetupScreen setup(desk, players);
    Chance chance = startChance(target.settings);
    for (Outcome outcome = Outcome::kNewGame; outcome != Outcome::kLeave;) {
        outcome = setup.run();
        if (outcome != Outcome::kGoOn)
            continue;
        if (hasComputers(players)) {
            ask(stage, kNoComputersYet);
            continue;
        }
        Match match(data.program.board, players, chance);
        outcome = MatchScreen(desk, match, chance).run();
    }
    return Error::success();
}

} // namespace reluva::cluemd
