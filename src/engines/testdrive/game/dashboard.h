// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The car from inside, round the view: its needles or numbers, steering
// wheel, gear lever and radar detector. See
// docs/engines/testdrive/systems/dashboard.md.

#include "common/types.h"
#include "engines/testdrive/game/canvas.h"
#include "engines/testdrive/game/driving.h"
#include "engines/testdrive/game/road_picture.h"
#include "engines/testdrive/game_data.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace reluva::testdrive {

/** Draws a car's dashboard on the screen: whole at a stage's start, and then what changes. */
class Dashboard {
public:
    /** `data` has to outlive this. */
    explicit Dashboard(const GameData &data) : _data(data) {}

    /** Finds the car's shapes. */
    Error load(size_t car);
    /** All that doesn't move. */
    void start(Canvas &screen);
    /** What a step changed. Each step has to be drawn, as it draws over the one before. */
    void draw(Canvas &screen, const DrivingState &state);

    /** Whether the radar detector is lit for a radar ahead, which it is for 8 steps in 16. */
    static bool isRadarNear(const DrivingState &state);

private:
    enum class Wheel : uint8_t { kLeft, kStraight, kRight };
    static constexpr size_t kWheels = 3;
    static constexpr size_t kRadarLights = 5;

    void drawRadar(Canvas &screen, const DrivingState &state) const;
    void turnWheel(Canvas &screen, int steering);
    void moveWheelMark(Canvas &screen, int steering);
    void drawInstruments(Canvas &screen, const DrivingState &state) const;
    void drawNeedles(Canvas &canvas, const DrivingState &state) const;
    void drawNumbers(Canvas &canvas, const DrivingState &state) const;
    void drawNumber(Canvas &canvas, int value, int unitsAt) const;
    void drawLever(Canvas &screen, const DrivingState &state);

    /** A part of the screen, kept to be put back. */
    struct Kept {
        Canvas pixels;
        Point at;
    };

    const GameData &_data;
    size_t _car = 0;
    const CarFigures *_figures = nullptr;
    Wheel _wheel = Wheel::kStraight;
    std::optional<Kept> _underMark; ///< What the mark on the wheel is drawn over.
    int _leverFor = 0;              ///< For how many more steps the gear lever stays in sight.
    bool _isLeverKept = false;      ///< It stays until it's put away (DrivingState::leverShown).
    bool _hasLeverMoved = false;    ///< Since it was last drawn.

    const Shape *_dash = nullptr;
    const Shape *_roof = nullptr;
    const Shape *_wheelLeft = nullptr;  ///< What's different of the wheel turned left, drawn by XOR.
    const Shape *_wheelRight = nullptr; ///< And turned right.
    OutlinedShape _wheelMark;
    const Shape *_instruments = nullptr;
    std::array<OutlinedShape, kWheels> _wheelOverInstruments;
    const Shape *_leverBox = nullptr;
    const Shape *_noLeverBox = nullptr;
    OutlinedShape _leverKnob;
    const Shape *_radarOff = nullptr;
    const Shape *_radarOn = nullptr;
    std::array<const Shape *, kRadarLights> _radarNear{}; ///< The nearest first.
    // Only the car without needles has these.
    std::array<const Shape *, 10> _digits{};
    const Shape *_speedBar = nullptr;
    std::array<const Shape *, 4> _revsBars{};
};

} // namespace reluva::testdrive
