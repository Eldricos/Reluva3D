// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace reluva {

/**
 * Key codes, the same whatever the backend. Printable keys are their
 * lower-case ASCII value ('a', '1'); everything else is one of these.
 */
namespace key {
constexpr uint32_t kUnknown = 0;
constexpr uint32_t kBackspace = 8;
constexpr uint32_t kTab = 9;
constexpr uint32_t kReturn = 13;
constexpr uint32_t kEscape = 27;
constexpr uint32_t kSpace = 32;
constexpr uint32_t kDelete = 127;

constexpr uint32_t kUp = 0x100;
constexpr uint32_t kDown = 0x101;
constexpr uint32_t kLeft = 0x102;
constexpr uint32_t kRight = 0x103;
constexpr uint32_t kInsert = 0x104;
constexpr uint32_t kHome = 0x105;
constexpr uint32_t kEnd = 0x106;
constexpr uint32_t kPageUp = 0x107;
constexpr uint32_t kPageDown = 0x108;
constexpr uint32_t kF1 = 0x110;  // F1..F12 are consecutive
constexpr uint32_t kKp0 = 0x120; // the numeric keypad's 0..9 are consecutive, whatever NumLock says
constexpr uint32_t kKpPeriod = 0x12a;
constexpr uint32_t kKpEnter = 0x12b;
constexpr uint32_t kKpPlus = 0x12c;
constexpr uint32_t kKpMinus = 0x12d;
constexpr uint32_t kKpMultiply = 0x12e;
constexpr uint32_t kKpDivide = 0x12f;

constexpr uint32_t kLShift = 0x130;
constexpr uint32_t kRShift = 0x131;
constexpr uint32_t kLCtrl = 0x132;
constexpr uint32_t kRCtrl = 0x133;
constexpr uint32_t kLAlt = 0x134;
constexpr uint32_t kRAlt = 0x135;
constexpr uint32_t kCapsLock = 0x136;
constexpr uint32_t kNumLock = 0x137;
constexpr uint32_t kScrollLock = 0x138;
constexpr uint32_t kPause = 0x139;
// A key whose character (unshifted) is past ASCII: this plus its code point.
constexpr uint32_t kCharacter = 0x10000;
} // namespace key

/** Bits of Event::mods: the modifier keys held, either side's. */
namespace keymod {
constexpr uint16_t kShift = 1 << 0;
constexpr uint16_t kCtrl = 1 << 1;
constexpr uint16_t kAlt = 1 << 2;
} // namespace keymod

/** What an Event says happened; the Event fields each kind uses are noted beside them. */
enum class EventType {
    kNone,
    kQuit,             // user closed the window: leave the engine and the app
    kReturnToLauncher, // user asked to go back to the launcher
    kKeyDown,
    kKeyUp,
    kMouseMove,
    kMouseDown,
    kMouseUp,
    kMouseWheel,
    kTextInput, // text typed, after the keyboard layout and dead keys (System::setTextInput)
    // The joystick (the first connected): a button by its number from 0,
    // an axis moved (its number in the device's order: x, y, then the
    // rest; -32768 to 32767, left and up negative), the hat's directions
    // (joyhat bits), and the joystick gone (all let go).
    kJoyButtonDown,
    kJoyButtonUp,
    kJoyAxis,
    kJoyHat,
    kJoyRemoved,
    // The window got or lost the keyboard's focus (the player switched to
    // another program and back), for games that pause meanwhile.
    kFocusGained,
    kFocusLost,
};

/** Bits of Event::joyHat: the directions a joystick's hat is held to (two at a diagonal). */
namespace joyhat {
constexpr uint8_t kUp = 1;
constexpr uint8_t kRight = 2;
constexpr uint8_t kDown = 4;
constexpr uint8_t kLeft = 8;
} // namespace joyhat

/** Which mouse button a MouseDown or MouseUp event is about. */
enum class MouseButton { kNone, kLeft, kRight, kMiddle };

/**
 * Something the player did, or the window had done to it, as
 * System::pollEvent gives it. Only the fields its type uses are set.
 */
struct Event {
    EventType type = EventType::kNone;
    uint32_t key = key::kUnknown; // KeyDown/KeyUp
    uint16_t mods = 0;            // KeyDown/KeyUp, and the mouse events (keymod bits)
    bool repeat = false;          // KeyDown auto-repeat
    bool consoleKey = false;      // KeyDown/KeyUp: the key under Escape, left of 1, whatever the layout makes it
    // mouse events, in game framebuffer pixels
    int mouseX = 0;
    int mouseY = 0;
    // MouseMove: how far the mouse moved, in its own units (System::setRelativeMouse)
    float moveX = 0;
    float moveY = 0;
    MouseButton button = MouseButton::kNone;
    int clicks = 0; // MouseDown/MouseUp: 1, or 2 for a double click, ...
    int wheelY = 0;
    char text[32] = {}; // TextInput: UTF-8, NUL-terminated
    int joyButton = 0;  // JoyButtonDown/JoyButtonUp
    int joyAxis = 0;    // JoyAxis
    int joyValue = 0;   // JoyAxis: -32768 to 32767
    uint8_t joyHat = 0; // JoyHat: joyhat bits held
    int joyPlayer = 0;  ///< Player index for calibrated events; legacy physical events use zero.
};

/**
 * A game controller's state, as System::readGamepad gives it: SDL's
 * gamepad layout (an Xbox-style pad). A racing wheel comes the same way:
 * the wheel as the left stick's X, the brake and accelerator as the
 * triggers, its buttons as the pad's.
 */
struct AuxiliaryInputState {
    float axes[32] = {};         ///< Raw joystick axes, separate from primary axes.
    uint32_t buttons = 0;        ///< Raw button indices.
    bool connected = false;      ///< False when disabled or unavailable.
    int axisCount = 0;           ///< Number of sampled physical axes.
    bool inputReady = true;      ///< False for suppressed reconnect samples.
    uint64_t deviceInstance = 0; ///< Backend connection identity.
};

/** A player controller sample, including explicitly assigned auxiliary devices. */
struct GamepadState {
    // Sticks -1..1 (left X, left Y, right X, right Y; +Y down), then the
    // triggers 0..1 (left, right).
    float axes[6] = {};
    float physicalAxes[32] = {};  ///< Raw physical axes, separate from calibrated axes.
    uint32_t virtualButtons = 0;  ///< Engine-local extended virtual joystick outputs, not physical input.
    uint32_t physicalButtons = 0; ///< Physical button indices, including shifters, up to 32.
    ///< Independent auxiliary samples.
    AuxiliaryInputState pedals;
    AuxiliaryInputState shifter;
    float clutch = 0; ///< Optional calibrated clutch pedal, zero when unavailable.
    // A bit for each GamepadButton held.
    uint32_t buttons = 0;
    std::string name;
    bool wheel = false;         // a racing wheel
    bool joystick = false;      // a joystick with forces, neither pad nor wheel (read as a wheel is)
    bool forceFeedback = false; // it can be given forces (a wheel's motor) or rumble (System::setGamepadForce)
    bool rumbleOnly = false;    // only rumble: no forces, no waves (System::addGamepadEffect)
    std::vector<std::pair<std::string, std::string>> bindingAliases; ///< Player-qualified mappings for this sample.
    uint64_t deviceInstance = 0; ///< Backend connection identity, zero when unavailable.
    bool inputReady = true;      ///< False while backend neutral-input arming suppresses a sample.
};

/**
 * The forces a game controller is to give (System::setGamepadForce), as
 * DirectInput and SDL's haptics describe them, along X (a wheel's turn, a
 * stick's left and right). A force's sign is the side it comes from: +1
 * from the right, pushing to the left. Gains are applied already.
 */
struct GamepadForce {
    float constant = 0;         // -1..1: a steady push
    float spring = 0;           // 0..1: how hard it's pulled to springCentre
    float springCentre = 0;     // -1..1
    float springSaturation = 1; // 0..1: the most the spring pulls with
    float damper = 0;           // 0..1: resisting being moved, by how fast
    float vibration = 0;        // 0..1: a periodic push, back and forth
    uint32_t vibrationPeriodMs = 0;
    bool vibrationSquare = false; // a square wave, else a sine
    bool autoCentre = false;      // the device's own centring spring (DirectInput's DIPROP_AUTOCENTER)
    /** Compared field by field, so a caller can skip passing on forces that haven't changed. */
    bool operator==(const GamepadForce &) const = default;
};
/** GamepadState::buttons' bits, by position on an Xbox-style pad (South is A). */
enum GamepadButton {
    kPadSouth,
    kPadEast,
    kPadWest,
    kPadNorth,
    kPadBack,
    kPadGuide,
    kPadStart,
    kPadLeftStick,
    kPadRightStick,
    kPadLeftShoulder,
    kPadRightShoulder,
    kPadUp,
    kPadDown,
    kPadLeft,
    kPadRight,
    kPadButtons
};

} // namespace reluva
