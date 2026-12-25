// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/audio/sounds.h"
#include "engines/carmen/game/chance.h"
#include "engines/carmen/game/screen.h"
#include "engines/carmen/ui/windows.h"

#include <cstdint>
#include <optional>

namespace reluva::carmen {

/**
 * Acme's lift, by which the player goes between the building's floors: 0
 * is the basement and 1 the lobby (docs/engines/carmen/systems/lift.md).
 */
class Lift {
public:
    Lift(Screen &screen, Sounds &sounds, Windows &windows, Chance &chance)
        : _screen(screen), _sounds(sounds), _windows(windows), _chance(chance) {}

    /** From the hall, waiting for the lift, till the player leaves the building. */
    void run();

private:
    // A pair of sliding doors, and what's behind them, on a canvas of its own.
    struct Doors {
        Rect way;
        const Picture *left = nullptr;
        const Picture *right = nullptr;
        Canvas behind;

        /** How far each opens. */
        int full() const { return way.width() / 2 - 4; }
        /** How far from closed each stands once open. */
        int open() const { return full() - 4; }
    };

    void hall();
    void inside();
    void arrive(int floor);
    void ride(int floor);
    void enter(int button);
    void ringAndWait();

    void drawDoors(Canvas &canvas, const Doors &doors, int apart) const;
    void showDoors(const Doors &doors, int apart);
    void slideDoors(const Doors &doors, int apart);
    void openDoors(const Doors &doors);
    void closeDoors(const Doors &doors);

    void drawArrow(Canvas &canvas, bool up, bool lit) const;
    void drawFloorLamp(Canvas &canvas, int floor, bool lit) const;
    void lightButton(int floor, bool lit);

    bool moves() const { return _floor <= 1; }
    void drawMoving(Canvas &canvas) const;
    Screen::Idle floorLife();

    Screen &_screen;
    Sounds &_sounds;
    Windows &_windows;
    Chance &_chance;

    std::optional<PictureBank> _pictures; // the hall's, then the lift's
    std::optional<PictureBank> _view;     // the floor's outside the doors
    Doors _doors;
    int _floor = 1;

    // What moves by itself in the view of the lowest two floors: which of its pictures, where it can be seen, and when
    // the next is due.
    int _moving = 0;
    Rect _seen;
    uint64_t _movesAt = 0;
};

} // namespace reluva::carmen
