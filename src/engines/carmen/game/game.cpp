// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/game/game.h"

#include "engines/carmen/game/chance.h"
#include "engines/carmen/game/lift.h"
#include "engines/carmen/game/screen.h"
#include "engines/carmen/game/title.h"
#include "engines/carmen/ui/windows.h"

namespace reluva::carmen {

namespace {

constexpr uint16_t kBuildingSet = 65;
constexpr int kBuildingBank = 6;
constexpr Rect kWhereArea{0, 124, 320, 138}; // DS:116
constexpr int kBuildingTicks = 144;

// Acme's building, and where it is (0000:01dc and 0000:0c1a).
void showBuilding(Screen &screen) {
    screen.reveal({});
    screen.restoreColors();
    Canvas next;
    next.picture(0, 0, screen.load(DataFile::kInterface, kBuildingSet, kBuildingBank)[0]);
    screen.reveal(next);
    screen.wait(kBuildingTicks);

    // In white, with black all round each letter.
    const auto letter = [&](const Rect &area, uint8_t color) {
        write(next, screen.font(), screen.data().program().text(Text::kWhere), area, Along::kCenter, Along::kCenter,
              color);
    };
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y) {
            Rect area = kWhereArea;
            area.translate(x, y);
            letter(area, 0);
        }
    letter(kWhereArea, 15);
    screen.canvas().copy(next, kWhereArea);
    screen.wait(kBuildingTicks);
}

} // namespace

Error play(System &sys, const GameData &data, Sounds &sounds, const std::map<std::string, std::string> &settings,
           uint32_t seed) {
    try {
        Screen screen(sys, data, settings);
        if (Error err = screen.open())
            return err;
        Chance chance(seed);
        Title(screen, sounds, chance).run();
        sounds.stop();
        showBuilding(screen);
        Windows windows(screen, sounds);
        Lift(screen, sounds, windows, chance).run();
    } catch (const Ending &ending) {
        return ending.why;
    }
    return Error::success();
}

} // namespace reluva::carmen
