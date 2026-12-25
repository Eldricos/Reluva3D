// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The intro: docs/engines/testdrive/systems/screens.md.

#include "common/types.h"
#include "engines/testdrive/game/display.h"
#include "engines/testdrive/game/leaving_car.h"
#include "engines/testdrive/game_data.h"

namespace reluva::testdrive {

/** The maker's name, a car that drives off, and the title. */
class Intro {
public:
    /** `display` and `data` have to outlive this. */
    Intro(Display &display, const GameData &data) : _display(display), _data(data) {}

    /** Finds its pictures. */
    Error load();
    /** Until its end, or until a key is typed, which it gives back. */
    DosKey play();

private:
    DosKey showMaker();
    DosKey showCar();
    DosKey dropTitle();
    DosKey showKeys();
    DosKey dissolveTo(const Canvas &picture, int ticks);

    Display &_display;
    const GameData &_data;
    const Shape *_maker = nullptr;
    const Shape *_presents = nullptr;
    const Shape *_copyright = nullptr;
    const Shape *_ball = nullptr;
    LeavingCar _car;
    const Shape *_title = nullptr;
    const Shape *_carKeys = nullptr;
    const Shape *_trademark = nullptr;
};

} // namespace reluva::testdrive
