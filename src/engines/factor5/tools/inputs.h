// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::factor5 {

/** What a tool's -keys can hold, for its help. */
extern const char *const kInputsHelp;

/** Something a player does at a moment of a tool's run of the game (-keys). */
struct TimedInput {
    enum class Kind { kKey, kClick, kMove, kStickX, kStickY, kTriggers, kPadButton };
    Kind kind = Kind::kKey;
    double at = 0;      ///< Seconds from the start.
    double held = 0.15; ///< Seconds: a few of the game's frames.
    uint32_t key = 0;   ///< kKey: as Event::key.
    int x = 0;          ///< kClick, kMove: where on the screen, or with `by`, how far.
    int y = 0;
    bool by = false;
    float stick = 0;     ///< kStickX, kStickY, kTriggers: from -1 to 1.
    uint32_t button = 0; ///< kPadButton: a GamepadButton.
};

/** Reads a -keys argument; false if a part of it can't be read. */
bool parseInputs(const std::string &text, std::vector<TimedInput> &out);

/** Turns inputs into what a window would report, as their moments come. */
class InputScript {
public:
    explicit InputScript(const std::vector<TimedInput> &inputs);

    /** The events due by `now` seconds, those given already left out. */
    std::vector<Event> due(double now);
    /** The controller as the inputs hold it, after due(). */
    const GamepadState &pad() const { return _pad; }

private:
    enum class Stage { kWaiting, kPointed, kDown, kDone };
    struct Entry {
        TimedInput input;
        Stage stage = Stage::kWaiting;
    };
    void press(const TimedInput &input, bool down, std::vector<Event> &out);

    std::vector<Entry> _inputs;
    GamepadState _pad;
    int _mouseX = 0;
    int _mouseY = 0;
};

} // namespace reluva::factor5
