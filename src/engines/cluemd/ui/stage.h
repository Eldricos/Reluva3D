// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/adventure_pointer.h"
#include "common/system.h"
#include "engines/cluemd/formats/program_data.h"
#include "engines/cluemd/render/canvas.h"

#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <string>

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
        kLeave,   ///< The window was closed, or the player wants the launcher back.
    };
    Kind kind = Kind::kNone;
    uint32_t key = 0; ///< common/events.h's codes.
    char letter = 0;  ///< Printable ASCII.
};

/** The game's screen with the pointer over it, and the player's mouse, keyboard and controller. */
class Stage {
public:
    /** `system` and `data` have to outlive it; `settings` are GameTarget's. */
    Stage(System &system, const GameData &data, const std::map<std::string, std::string> &settings);

    /** What's shown, from the next show() or next(). */
    Canvas &canvas() { return _canvas; }
    /** Shows the canvas, and the pointer over it. */
    void show();

    /** The clock, in milliseconds. */
    uint64_t now() const { return _system.getMillis(); }
    static constexpr uint64_t kForever = UINT64_MAX;
    /**
     * Shows the canvas until the player does something, or until the clock
     * says `until`: then the kind is kNone. After kLeave there's only that.
     */
    Input next(uint64_t until = kForever);
    /** Gives `input` back, for the next next(). */
    void putBack(const Input &input) { _inputs.push_front(input); }

    /** Where the pointer points, in the screen's pixels. */
    Point pointer() const { return _pointer; }
    /** Whether the pointer is drawn. */
    void setPointerShown(bool shown) { _pointerShown = shown; }
    /** Its other shape. */
    void changePointer() { _shape = _shape == kArrow ? kMagnifyingGlass : kArrow; }
    /** Whether letters are typed, rather than keys pressed. */
    void setTyping(bool typing);

private:
    void take(const Event &event);

    System &_system;
    const std::array<Surface, kPointerShapes> &_pointers;
    input::AdventurePointer _source;
    bool _keysBound = false;
    std::deque<Input> _inputs;
    Canvas _canvas;
    Surface _frame;
    Point _pointer;
    PointerShape _shape = kMagnifyingGlass;
    bool _pointerShown = false;
    bool _typing = false;
};

} // namespace reluva::cluemd
