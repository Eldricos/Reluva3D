// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/game/game.h"

#include "engines/carmen/game/agency.h"
#include "engines/carmen/game/chance.h"
#include "engines/carmen/game/career.h"
#include "engines/carmen/game/chronoskimmer.h"
#include "engines/carmen/game/lift.h"
#include "engines/carmen/game/places.h"
#include "engines/carmen/game/rooms.h"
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

Error play(System &sys, const GameData &data, Sounds &sounds, const Session &session) {
    Agency agency(session.saves);
    if (Error err = agency.open())
        return err;
    try {
        Screen screen(sys, data, session.settings);
        if (Error err = screen.open())
            return err;
        Chance chance(session.seed);
        Places places;
        if (Error err = places.open(data.file(DataFile::kPlaces), chance))
            return err;
        Title(screen, sounds, chance).run();
        sounds.stop();
        showBuilding(screen);
        Windows windows(screen, sounds);
        Rooms rooms(screen, sounds, windows, chance, agency);
        Lift lift(screen, sounds, windows, chance, rooms);
        const auto answers = session.settings.find(kEncyclopediaAnswers);
        const bool showAnswer = answers == session.settings.end() || answers->second != "0";
        Chronoskimmer chronoskimmer(screen, sounds, windows, chance, places, agency, session.year, showAnswer);
        lift.hall();
        while (lift.ride()) {
            chronoskimmer.use();
            agency.signOut();
        }
    } catch (const Ending &ending) {
        return ending.why;
    }
    return Error::success();
}

} // namespace reluva::carmen
