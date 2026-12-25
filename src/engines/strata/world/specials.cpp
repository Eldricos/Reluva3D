// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/world/specials.h"

#include <array>

namespace reluva::strata {

namespace {

// The ids are what maps store as names; new ones go at the end.
const LineSpecial kSpecials[] = {
    {1, "door", "Door (Use)", Trigger::kUseRepeat, Action::kDoor},
    {2, "door_red", "Red Key Door (Use)", Trigger::kUseRepeat, Action::kDoor, KeyColor::kRed},
    {3, "door_blue", "Blue Key Door (Use)", Trigger::kUseRepeat, Action::kDoor, KeyColor::kBlue},
    {4, "door_yellow", "Yellow Key Door (Use)", Trigger::kUseRepeat, Action::kDoor, KeyColor::kYellow},
    {5, "door_open_switch", "Open Door (Switch)", Trigger::kUseOnce, Action::kDoorOpen},
    {6, "door_open_walk", "Open Door (Walk Over)", Trigger::kWalkOnce, Action::kDoorOpen},
    {7, "door_close_walk", "Close Door (Walk Over)", Trigger::kWalkOnce, Action::kDoorClose},
    {8, "door_open_shoot", "Open Door (Shoot)", Trigger::kShoot, Action::kDoorOpen},
    {9, "lift", "Lift (Use)", Trigger::kUseRepeat, Action::kLift},
    {10, "lift_walk", "Lift (Walk Over)", Trigger::kWalkRepeat, Action::kLift},
    {11, "floor_raise_switch", "Raise Floor (Switch)", Trigger::kUseOnce, Action::kFloorRaise},
    {12, "floor_lower_switch", "Lower Floor (Switch)", Trigger::kUseOnce, Action::kFloorLower},
    {13, "floor_raise_walk", "Raise Floor (Walk Over)", Trigger::kWalkOnce, Action::kFloorRaise},
    {14, "floor_lower_walk", "Lower Floor (Walk Over)", Trigger::kWalkOnce, Action::kFloorLower},
    {15, "crusher_walk", "Start Crusher (Walk Over)", Trigger::kWalkOnce, Action::kCrusher},
    {16, "lights_on_switch", "Lights On (Switch)", Trigger::kUseRepeat, Action::kLightsOn},
    {17, "lights_off_switch", "Lights Off (Switch)", Trigger::kUseRepeat, Action::kLightsOff},
    {18, "lights_off_walk", "Lights Off (Walk Over)", Trigger::kWalkOnce, Action::kLightsOff},
    {19, "teleport", "Teleport (Walk Over)", Trigger::kWalkRepeat, Action::kTeleport},
    {20, "exit", "Exit (Switch)", Trigger::kUseOnce, Action::kExit},
    {21, "exit_walk", "Exit (Walk Over)", Trigger::kWalkOnce, Action::kExit},
    {22, "exit_secret", "Secret Exit (Switch)", Trigger::kUseOnce, Action::kSecretExit},
    {23, "message", "Message (Use)", Trigger::kUseRepeat, Action::kMessage},
    {24, "message_walk", "Message (Walk Over)", Trigger::kWalkOnce, Action::kMessage},
    {25, "scroll", "Scrolling Texture", Trigger::kNone, Action::kScroll},
    {26, "door_open_red_switch", "Open Door (Red Key Switch)", Trigger::kUseOnce, Action::kDoorOpen, KeyColor::kRed},
    {27, "door_open_blue_switch", "Open Door (Blue Key Switch)", Trigger::kUseOnce, Action::kDoorOpen, KeyColor::kBlue},
    {28, "door_open_yellow_switch", "Open Door (Yellow Key Switch)", Trigger::kUseOnce, Action::kDoorOpen,
     KeyColor::kYellow},
};

constexpr std::array<const char *, size_t(LightFx::kCount)> kLightFxNames = {"none", "flicker", "strobe", "strobe_slow",
                                                                             "glow"};

} // namespace

std::span<const LineSpecial> lineSpecials() {
    return kSpecials;
}

const LineSpecial *lineSpecial(int id) {
    for (const LineSpecial &s : kSpecials)
        if (s.id == id)
            return &s;
    return nullptr;
}

int lineSpecialId(std::string_view name) {
    for (const LineSpecial &s : kSpecials)
        if (name == s.name)
            return s.id;
    return 0;
}

const char *lightFxName(LightFx fx) {
    const size_t i = size_t(fx);
    return i < kLightFxNames.size() ? kLightFxNames[i] : "none";
}

LightFx lightFxFromName(std::string_view name) {
    for (size_t i = 0; i < kLightFxNames.size(); ++i)
        if (name == kLightFxNames[i])
            return LightFx(i);
    return LightFx::kNone;
}

} // namespace reluva::strata
