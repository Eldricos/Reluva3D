// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/game/game.h"

#include "engines/cluemd/detection.h"
#include "engines/cluemd/game/game_data.h"
#include "engines/cluemd/game/players.h"
#include "engines/cluemd/ui/desk.h"
#include "engines/cluemd/ui/opening.h"
#include "engines/cluemd/ui/setup_screen.h"

#include <span>

namespace reluva::cluemd {

namespace {

// Reluva's own, in the game's form.
constexpr const char *kNoGameYet = "[0][|The game itself can't be|played in Reluva yet.][Ok]";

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
    for (Outcome outcome = setup.run(); outcome != Outcome::kLeave; outcome = setup.run())
        if (outcome == Outcome::kPressed)
            ask(stage, kNoGameYet);
    return Error::success();
}

} // namespace reluva::cluemd
