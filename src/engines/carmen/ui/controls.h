// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"
#include "common/system.h"
#include "graphics/draw.h"

#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::carmen {

/** What the player did, as the game takes it. */
enum class Input {
    kNone,
    kChoose, ///< Takes what the pointer is on.
    kCancel,
    kLeft, ///< Moves the pointer to the button on that side.
    kRight,
    kUp,
    kDown,
    kNext, ///< Moves the pointer to the next button of all there are.
    kPageUp,
    kPageDown,
    kDelete,
    kMode, ///< Goes between the mouse and the keyboard.
    kVersion,
    kSound, ///< Turns the sound on or off.
    kQuit,
    kOther, ///< A key that does nothing else, for "press any key".
};

/** Every control the game has, for Game Controls. */
std::vector<input::Action> playActions();

/**
 * The player's mouse, keys and controllers, as Game Controls binds them,
 * turned into what the game takes. Any of them works at any time.
 */
class Controls {
public:
    /** With the bindings kept in the settings given, or the defaults where there are none. */
    explicit Controls(const std::map<std::string, std::string> &settings);

    /** Takes in all that has happened since the last call; at least one call each time the game waits. */
    void gather(System &sys);

    /** The next thing the player did, or kNone. */
    Input take();
    /** Whether the player has closed the window, or gone back to the launcher. */
    bool leaving() const { return _leaving; }

    /** Has the keys type from now on, or give inputs again. While they type, only the mouse and controllers give any. */
    void type(bool on);
    /**
     * What has been typed since the last call: characters, and '\b' for a
     * key that takes one back, '\r' for one that ends it, and '\x1b' for
     * the one that gives it up.
     */
    std::string typed() { return std::exchange(_typed, {}); }

    /** Where the pointer is, on the game's screen. */
    ///@{
    Point pointer() const { return {int(_x), int(_y)}; }
    void movePointer(Point to);
    ///@}

private:
    static constexpr size_t kInputs = size_t(Input::kOther);

    void event(const Event &ev);
    bool typing(const Event &ev);
    /** Moves the pointer by the stick, if that's being pushed. */
    bool steer(float seconds);
    void sample(uint64_t now);

    input::Resolver _resolver;
    std::vector<std::string> _reserved; // every input an action is bound to
    std::deque<Input> _inputs;
    std::array<bool, kInputs> _held{};
    std::array<uint64_t, kInputs> _repeatAt{}; // in milliseconds, for those that repeat while held
    uint64_t _last = 0;                        // when gather() was last called
    bool _active = false;                      // whether anything was held then, or had just changed
    bool _typing = false;
    std::string _typed;
    bool _leaving = false;
    float _x;
    float _y;
};

} // namespace reluva::carmen
