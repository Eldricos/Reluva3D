// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A PC's keyboard, as the games see it: what's held and what was last
// pressed, with the launcher's controls pressing the keys they stand for.

#include "common/input_actions.h"
#include "common/system.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::keen {

/** Thrown when the player leaves the game, wherever it waits; the engine's run() catches it. */
struct GameLeft {};

/** A PC keyboard's numbers for its keys (its scan codes), those that the games ask for. */
namespace scan {
constexpr uint8_t kEscape = 0x01;
constexpr uint8_t k1 = 0x02;
constexpr uint8_t k2 = 0x03;
constexpr uint8_t kBackspace = 0x0e;
constexpr uint8_t kTab = 0x0f;
constexpr uint8_t kQ = 0x10;
constexpr uint8_t kW = 0x11;
constexpr uint8_t kE = 0x12;
constexpr uint8_t kR = 0x13;
constexpr uint8_t kT = 0x14;
constexpr uint8_t kY = 0x15;
constexpr uint8_t kI = 0x17;
constexpr uint8_t kO = 0x18;
constexpr uint8_t kP = 0x19;
constexpr uint8_t kEnter = 0x1c;
constexpr uint8_t kCtrl = 0x1d;
constexpr uint8_t kA = 0x1e;
constexpr uint8_t kS = 0x1f;
constexpr uint8_t kD = 0x20;
constexpr uint8_t kF = 0x21;
constexpr uint8_t kG = 0x22;
constexpr uint8_t kH = 0x23;
constexpr uint8_t kJ = 0x24;
constexpr uint8_t kK = 0x25;
constexpr uint8_t kL = 0x26;
constexpr uint8_t kLeftShift = 0x2a;
constexpr uint8_t kZ = 0x2c;
constexpr uint8_t kC = 0x2e;
constexpr uint8_t kV = 0x2f;
constexpr uint8_t kB = 0x30;
constexpr uint8_t kN = 0x31;
constexpr uint8_t kM = 0x32;
constexpr uint8_t kRightShift = 0x36;
constexpr uint8_t kAlt = 0x38;
constexpr uint8_t kSpace = 0x39;
constexpr uint8_t kF1 = 0x3b;
constexpr uint8_t kF2 = 0x3c;
constexpr uint8_t kF3 = 0x3d;
constexpr uint8_t kF4 = 0x3e;
constexpr uint8_t kF5 = 0x3f;
constexpr uint8_t kF7 = 0x41;
constexpr uint8_t kF9 = 0x43;
constexpr uint8_t kF10 = 0x44;
constexpr uint8_t kHome = 0x47;
constexpr uint8_t kUp = 0x48;
constexpr uint8_t kPageUp = 0x49;
constexpr uint8_t kLeft = 0x4b;
constexpr uint8_t kRight = 0x4d;
constexpr uint8_t kEnd = 0x4f;
constexpr uint8_t kDown = 0x50;
constexpr uint8_t kPageDown = 0x51;
constexpr uint8_t kDelete = 0x53;
} // namespace scan

/** One of the launcher's Game Controls, and the key it presses, or 0 for one that Keyboard::acting() tells of. */
struct ControlKey {
    input::Action action;
    uint8_t scanCode = 0;
};

/** The actions alone, as the launcher has them. */
std::vector<input::Action> actionsOf(const std::vector<ControlKey> &controls);

/** The keyboard, a joystick's buttons and the like. Everything that waits does it here, and hears the player. */
class Keyboard {
public:
    /**
     * @param settings The game's, as GameTarget::settings has them.
     * @param quit     Asks whether to leave after all; given whether to go to the launcher.
     */
    Keyboard(System &system, const std::vector<ControlKey> &controls,
             const std::map<std::string, std::string> &settings, std::function<bool(bool)> quit);

    /** Hears what has been pressed. Throws GameLeft if the player leaves. */
    void poll();
    /** The same until the system's clock says so many milliseconds. */
    void waitUntil(uint64_t ms);

    /** Whether a key is down, until clear(). */
    bool held(uint8_t scanCode) const { return _held[scanCode]; }
    /** Whether one of the launcher's controls is. */
    bool acting(std::string_view action) const;
    /** The last key pressed, 0 after clear(). */
    uint8_t last() const { return _last & 0x7f; }
    /** The character of a key pressed and not yet taken, 1 for one without, or 0 if there's none. */
    char waiting() const;
    /** Takes it. */
    void take() { _last &= 0x7f; }
    /** Forgets which was the last, but not what's down. */
    void forgetLast() { _last = 0; }
    /** While the player types, a key is only its own, whatever the launcher has it do. */
    void setTyping(bool on) { _typing = on; }
    /** Forgets every key. */
    void clear();

private:
    /** One of the launcher's controls, as it was when an input last changed. */
    struct ActionState {
        std::string id;
        uint8_t scanCode; // the key it presses, or 0
        bool down = false;
        uint64_t until = 0; // for a turn of the wheel, or the mouse moved: how long it's down, or 0
    };

    void keyEvent(const Event &event);
    void press(uint8_t scanCode, bool down);
    /**
     * @param typed  Whether a key has just been typed, which then isn't an action's.
     * @param turned Whether what has just come has no end of its own: the wheel or the mouse's movement.
     */
    void readActions(bool typed, bool turned = false);
    void readPads();

    System &_sys;
    std::function<bool(bool)> _quit;
    input::Resolver _resolver;
    std::vector<std::string> _bound; // every input that's bound to an action
    std::vector<ActionState> _actions;
    std::array<bool, 2> _hasPad = {};
    uint64_t _nextPads = 0; // when they're read again, in milliseconds
    std::array<bool, 128> _held = {};
    uint8_t _last = 0; // the scan code, with 0x80 until it's taken
    bool _typing = false;
};

/** A key's scan code by its number in events; 0 for one that an old keyboard hasn't got. */
uint8_t scanCode(uint32_t key);

/** What the games' own tables have for a key: its character in lower case, 1 for a key without, or 0. */
char keyCharacter(uint8_t scanCode);

/** A letter as a capital; anything else as it is. */
constexpr char upperCase(char c) {
    return c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
}

} // namespace reluva::keen
