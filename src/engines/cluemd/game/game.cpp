// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/game/game.h"

#include "engines/cluemd/detection.h"
#include "engines/cluemd/game/chance.h"
#include "engines/cluemd/game/computers.h"
#include "engines/cluemd/game/game_data.h"
#include "engines/cluemd/game/match.h"
#include "engines/cluemd/game/saved_game.h"
#include "engines/cluemd/ui/desk.h"
#include "engines/cluemd/ui/match_screen.h"
#include "engines/cluemd/ui/opening.h"
#include "engines/cluemd/ui/setup_screen.h"

#include <charconv>
#include <cstdint>
#include <map>
#include <random>
#include <span>
#include <string>
#include <system_error>

namespace reluva::cluemd {

namespace {

std::string setting(const std::map<std::string, std::string> &settings, const char *key) {
    const auto found = settings.find(key);
    return found == settings.end() ? std::string() : found->second;
}

Chance startChance(const std::map<std::string, std::string> &settings) {
    const auto kind =
        setting(settings, kRandomNumbers) == kOriginalNumbers ? Chance::Kind::kOriginal : Chance::Kind::kReluva;
    uint32_t seed = 0;
    if (const std::string given = setting(settings, kSeed);
        std::from_chars(given.data(), given.data() + given.size(), seed).ec != std::errc())
        seed = std::random_device{}();
    return {kind, kind == Chance::Kind::kOriginal ? seed % 100 : seed};
}

} // namespace

Error play(System &system, const GameTarget &target) {
    const Display display = setting(target.settings, kGraphics) == kCgaGraphics ? Display::kCga : Display::kEga;
    GameData data;
    if (Error err = loadGame(target.path, display, data))
        return err;
    if (setting(target.settings, kPictureShape) != kSquarePixels)
        system.setPictureShape(4, 3); // as its monitors were
    if (Error err = system.initGraphics(kScreenW, kScreenH, PixelFormat::kCLUT8))
        return err;
    const std::span<const Color> colours = palette(display);
    system.setPalette(colours.data(), 0, int(colours.size()));
    system.setWindowTitle(kTitle);
    system.setMouseCursorVisible(false);

    Stage stage(system, data, target.settings);
    Desk desk(stage, data, target.savePath);
    SavedGame game; // to go on with: its match, if there's one, or the choice of players
    if (target.resumeSave.empty()) {
        showOpening(stage, data.pictures);
    } else {
        if (Error err = desk.load(target.resumeSave))
            return err;
        game = desk.takeLoaded();
    }
    stage.setPointerShown(true);
    Chance chance = startChance(target.settings);
    const Levels levels = setting(target.settings, kComputerLevels) == kThreeLevels ? Levels::kThree : Levels::kOne;
    for (Outcome outcome = Outcome::kGoOn; outcome != Outcome::kLeave;) {
        if (game.match) {
            outcome = MatchScreen(desk, *game.match, chance, levels).resume(game);
        } else {
            outcome = SetupScreen(desk, game.players).run();
            if (outcome == Outcome::kGoOn) {
                Match match(data.program.board, game.players, chance);
                outcome = MatchScreen(desk, match, chance, levels).run();
            }
        }
        game.match.reset();
        if (outcome == Outcome::kLoaded)
            game = desk.takeLoaded();
    }
    return Error::success();
}

} // namespace reluva::cluemd
