// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/audio/sounds.h"
#include "engines/carmen/game/agency.h"
#include "engines/carmen/game/case.h"
#include "engines/carmen/game/chance.h"
#include "engines/carmen/game/dashboard.h"
#include "engines/carmen/game/places.h"
#include "engines/carmen/game/screen.h"
#include "engines/carmen/ui/windows.h"

namespace reluva::carmen {

/**
 * The machine that agents solve their cases with, over the whole screen. It
 * lasts for a run of the game, as what its cases go round does.
 */
class Chronoskimmer {
public:
    /** @param year Today's. */
    Chronoskimmer(Screen &screen, Sounds &sounds, Windows &windows, Chance &chance, const Places &places,
                  Agency &agency, int year);

    /** Opens it for the agent who has signed in, and has them solve cases till they go home. */
    void use();

private:
    /** Shows it closed, where Acme is, and opens it. */
    void open(Dashboard &dashboard);
    /** Slides its lid off the works. */
    void slideLid(Dashboard &dashboard, const PictureBank &panels);
    /** Slides its screen in over them. */
    void slideScreen(Dashboard &dashboard, const PictureBank &panels);
    /** Has it check itself, as it does for the first case of all. */
    void checkSystems(Dashboard &dashboard);

    Screen &_screen;
    Sounds &_sounds;
    Windows &_windows;
    Chance &_chance;
    const Places &_places;
    Agency &_agency;
    int _year;
    Varieties _varieties;
    bool _checked = false;
};

} // namespace reluva::carmen
