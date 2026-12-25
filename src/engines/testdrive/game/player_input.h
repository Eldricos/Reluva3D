// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the player does, by whatever they've bound to it in Game Controls:
// docs/engines/testdrive/systems/controls.md.

#include "common/events.h"
#include "common/input_actions.h"
#include "common/settings.h"

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::testdrive {

/** What an input is for. */
enum class Act : uint8_t {
    kNone,  ///< Nothing bound to it: a key is what it was in the original.
    kOther, ///< A key whose own act now has another: it's any key, and no more.
    // While driving.
    kAccelerate,
    kBrake,
    kSteerLeft,
    kSteerRight,
    kGearUp,
    kGearDown,
    kGearLever, ///< A joystick's button: while it's held, the directions move the lever.
    kShowLever,
    kSwitchLever,
    kLeave,
    // On the other screens.
    kUp,
    kDown,
    kLeft,
    kRight,
    kSelect,
    kBack,
    kYes,
    // On both.
    kPause,
    kSoundOn,
    kSoundOff
};

/** Whether it's one of the four that count for as long as they're held. */
bool isDirection(Act act);

/** Something the player did. */
struct Input {
    enum class Change : uint8_t { kPressed, kRepeated, kReleased };
    Act act = Act::kNone;
    Change change = Change::kPressed;
    Event event = {}; ///< What it came of; none for a controller's.
};

/**
 * Turns events and controllers into the game's acts. Those of the driving
 * count while it's on, and the other screens' otherwise.
 */
class PlayerInput {
public:
    enum class Place : uint8_t { kScreens, kDriving };

    /** The controls as Game Controls lists them. */
    static const std::vector<input::Action> &actions();

    /** @param settings The game's, with the bindings changed and the transmission. */
    explicit PlayerInput(const std::map<std::string, std::string> &settings = {});

    /** Lets everything go, though a direction that a controller still holds counts anew. */
    void setPlace(Place place);
    /** While a name is typed, keys without Ctrl are only what they are. */
    void setTyping(bool isTyping) { _isTyping = isTyping; }

    void take(const Event &event);
    /** Once a tick; null without a controller. */
    void poll(const GamepadState *pad);
    /** The next thing done, false if there's none. */
    bool next(Input &input);

    bool hasController() const { return _hasController; }
    /** How far a racing wheel is turned, -1 (left) to 1, unless it's something else that steers. */
    std::optional<float> wheel() const { return _isWheelSteering ? std::optional(_wheel) : std::nullopt; }
    /**
     * The gear that an H-pattern shifter is in, 0 for neutral; none until it has been in neutral.
     * @param gears How many the car has.
     * @param now   The one it's in, which takes no clutch.
     */
    std::optional<int> gear(int gears, int now);
    /** Has the shifter go to neutral before it counts again. */
    void resetGear() { _gears.reset(); }

private:
    /** A key or mouse button that's down. */
    struct Held {
        uint32_t input;
        std::vector<Act> acts;
    };
    /** The controls that work at once, by resolvers of their own as they have contexts of their own. */
    struct Resolvers {
        std::vector<input::Resolver> parts;
        void configure(const std::map<std::string, std::string> &settings);
        void setPlace(Place place);
        std::set<Act> acts(const Event &event);
    };

    std::vector<Act> actsOf(Event event);
    void press(uint32_t input, const Event &event);
    void release(uint32_t input, const Event &event);
    void add(Act act, Input::Change change, const Event &event = {});
    bool isHeld(Act act) const;
    uint16_t boundModifiers() const;
    std::set<Act> polledActs(const GamepadState &pad);

    Resolvers _bound;     ///< For one event at a time.
    Resolvers _byDefault; ///< The same, by the game's own keys.
    Resolvers _polled;    ///< Without the keyboard and mouse buttons.
    std::vector<Held> _held;
    std::set<Act> _polledHeld;
    std::deque<Input> _inputs;
    Place _place = Place::kScreens;
    bool _isTyping = false;
    bool _isPlaceNew = true;
    bool _hasController = false;
    bool _hasMoved = false; ///< A joystick or the mouse, by events, since the last poll.
    bool _isWheelSteering = false;
    float _wheel = 0;
    float _clutch = 0;
    settings::TransmissionProfile _transmission;
    settings::GearSelector _gears;
    AuxiliaryInputState _shifter;
};

} // namespace reluva::testdrive
