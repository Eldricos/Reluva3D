// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/adventure_pointer.h"
#include "common/system.h"
#include "engines/cluemd/formats/program_data.h"
#include "engines/cluemd/render/canvas.h"
#include "engines/cluemd/ui/bell.h"
#include "engines/cluemd/ui/menu_bar.h"

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <string_view>

// What the game shows on and hears from
// (docs/engines/cluemd/systems/interface.md).

namespace reluva::cluemd {

struct GameData;

/** Something the player did. The pointer is then where they did it (Stage::pointer). */
struct Input {
    enum class Kind : uint8_t {
        kNone,
        kMove,
        kPress,   ///< The left button went down.
        kRelease, ///< It came up.
        kKey,     ///< `key` went down, or repeats.
        kLetter,  ///< `letter` was typed, while Stage::setTyping is on.
        kLetGo,   ///< The button is up, but the player let go of it nowhere: the window lost the focus.
        kCommand, ///< `command` was given without its menu.
        kLeave,   ///< The window was closed, or the player wants the launcher back.
    };
    Kind kind = Kind::kNone;
    uint32_t key = 0; ///< common/events.h's codes.
    char letter = 0;  ///< Printable ASCII.
    Command command = Command::kNone;
};

/** How long a number of the display's frames last, in milliseconds: EGA shows 60 a second. */
constexpr uint64_t frames(int count) {
    return uint64_t(count) * 1000 / 60;
}

/** The game's screen with the pointer over it, its bell, and the player's mouse, keyboard and controller. */
class Stage {
public:
    /** `system` and `data` have to outlive it; `settings` are GameTarget's. */
    Stage(System &system, const GameData &data, const std::map<std::string, std::string> &settings);

    /** What answers the alerts instead of the player, for tools that play without one. */
    std::function<int(std::string_view)> answerAlerts;

    /** What's shown, from the next show() or next(). */
    Canvas &canvas() { return _canvas; }
    /** Shows the canvas, and the pointer over it. */
    void show();

    /** The clock, in milliseconds. */
    uint64_t now() const { return _system.getMillis(); }
    static constexpr uint64_t kForever = UINT64_MAX;
    /**
     * When so many milliseconds will be over. Straight after another wait
     * they count from when that one should have ended, so that a row of them
     * takes as long at any frame rate.
     */
    uint64_t in(uint64_t ms) const;
    /**
     * Shows the canvas until the player does something, or until the clock
     * says `until`: then the kind is kNone. After kLeave there's only that.
     */
    Input next(uint64_t until = kForever);
    /** How a hold() ended. */
    enum class Held : uint8_t {
        kOver,  ///< It took as long as it should.
        kCut,   ///< The player pressed something to go on.
        kLeave, ///< They want to leave; next() says so too.
    };
    /** Shows the canvas for so many milliseconds; a press, Enter or Escape cuts it short. */
    Held hold(uint64_t ms);
    /** Waits for the button to come up, if it's down. */
    void waitForRelease();

    /** Gives `input` back, for the next next(). */
    void putBack(const Input &input) { _inputs.push_front(input); }

    /** Where the pointer points, in the screen's pixels. */
    Point pointer() const { return _pointer; }
    /** Whether the pointer is drawn. */
    void setPointerShown(bool shown) { _pointerShown = shown; }
    /** Its other shape. */
    void changePointer() { _shape = _shape == kArrow ? kMagnifyingGlass : kArrow; }
    /** Rings the computer's bell. The game goes on meanwhile. */
    void ring() { _bell.ring(); }
    /** Whether letters are typed, rather than keys pressed. */
    void setTyping(bool typing);

private:
    void take(const Event &event);

    System &_system;
    const std::array<Surface, kPointerShapes> &_pointers;
    Bell _bell;
    input::AdventurePointer _source;
    bool _keysBound = false;
    std::deque<Input> _inputs;
    Canvas _canvas;
    Surface _frame;
    Point _pointer;
    PointerShape _shape = kMagnifyingGlass;
    bool _pointerShown = false;
    bool _typing = false;
    bool _down = false;   // the button, as of the last input given
    bool _focused = true; // the window, as of the last event taken
    uint64_t _overAt = 0; // when the last wait that ran out should have
};

} // namespace reluva::cluemd
