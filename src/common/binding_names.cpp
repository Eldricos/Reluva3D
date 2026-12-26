// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/binding_names.h"

#include "common/events.h"

#include <array>
#include <cctype>
#include <map>

namespace reluva::input {

namespace {

// In GamepadButton's order, as input_actions' pad: tokens name them.
constexpr std::array<const char *, kPadButtons> kPadTokens = {
    "GamepadFaceDown", "GamepadFaceRight", "GamepadFaceLeft", "GamepadFaceUp",   "GamepadBack",
    "GamepadGuide",    "GamepadStart",     "GamepadL3",       "GamepadR3",       "GamepadL1",
    "GamepadR1",       "GamepadDpadUp",    "GamepadDpadDown", "GamepadDpadLeft", "GamepadDpadRight"};
constexpr std::array<const char *, kPadButtons> kPadNames = {"South Button (A / Cross)",
                                                             "East Button (B / Circle)",
                                                             "West Button (X / Square)",
                                                             "North Button (Y / Triangle)",
                                                             "Back",
                                                             "Guide",
                                                             "Start",
                                                             "Left Stick Press",
                                                             "Right Stick Press",
                                                             "Left Shoulder",
                                                             "Right Shoulder",
                                                             "D-Pad Up",
                                                             "D-Pad Down",
                                                             "D-Pad Left",
                                                             "D-Pad Right"};

std::string spaced(const std::string &name) {
    std::string out;
    int letters = 0;
    for (const char c : name) {
        const bool upper = std::isupper(static_cast<unsigned char>(c)) != 0;
        const bool digit = std::isdigit(static_cast<unsigned char>(c)) != 0;
        if (!out.empty() && ((upper && std::islower(static_cast<unsigned char>(out.back()))) || (digit && letters > 1)))
            out += ' ';
        letters = std::isalpha(static_cast<unsigned char>(c)) ? letters + 1 : 0;
        out += c;
    }
    return out;
}

std::string stickName(int axis, int direction, bool driving) {
    if (driving && axis == 0)
        return direction > 0 ? "Steer Right" : direction < 0 ? "Steer Left" : "Steering";
    const std::string stick = axis < 2 ? "Left Stick" : "Right Stick";
    if (axis % 2 == 0)
        return stick + (direction > 0 ? " Right" : direction < 0 ? " Left" : " X");
    return stick + (direction > 0 ? " Down" : direction < 0 ? " Up" : " Y");
}

} // namespace

const char *padToken(int button) {
    return button >= 0 && button < kPadButtons ? kPadTokens[size_t(button)] : "";
}

const char *padButtonName(int button) {
    return button >= 0 && button < kPadButtons ? kPadNames[size_t(button)] : "";
}

std::string bindingName(const std::string &token, bool driving) {
    const auto colon = token.find(':');
    if (colon == std::string::npos)
        return token;
    std::string family = token.substr(0, colon);
    const std::string value = token.substr(colon + 1);
    std::string player;
    if (family.size() > 1 && family.back() == '2') {
        family.pop_back();
        player = "Player 2 ";
    }
    int direction = 0;
    std::string index = value;
    if (!index.empty() && (index.back() == '+' || index.back() == '-')) {
        direction = index.back() == '+' ? 1 : -1;
        index.pop_back();
    }
    const std::string sign = direction > 0 ? "+" : direction < 0 ? "-" : "";
    if (family == "key") {
        const auto plus = value.rfind('+');
        // "Ctrl+Shift+" stays; only the key's own name is spelt out.
        return plus == std::string::npos || plus + 1 == value.size()
                   ? spaced(value)
                   : value.substr(0, plus + 1) + spaced(value.substr(plus + 1));
    }
    if (family == "pad") {
        for (int i = 0; i < kPadButtons; ++i)
            if (value == kPadTokens[size_t(i)])
                return player + kPadNames[size_t(i)];
        return token;
    }
    if (family == "axis") {
        const int axis = index.size() == 1 && index[0] >= '0' && index[0] <= '5' ? index[0] - '0' : -1;
        if (axis < 0)
            return token;
        if (axis == 4)
            return player + (driving ? "Brake (Left Trigger)" : "Left Trigger");
        if (axis == 5)
            return player + (driving ? "Accelerator (Right Trigger)" : "Right Trigger");
        return player + stickName(axis, direction, driving);
    }
    if (family == "clutch")
        return std::string(value == "2" ? "Player 2 " : "") + "Clutch";
    static const std::map<std::string, std::string> kRaw = {
        {"physical", "Controller Button "}, {"physicalaxis", "Controller Axis "}, {"pedalbutton", "Pedals Button "},
        {"pedalaxis", "Pedals Axis "},      {"shifterbutton", "Shifter Button "}, {"shifteraxis", "Shifter Axis "},
        {"joybutton", "Joystick Button "},  {"joyaxis", "Joystick Axis "}};
    if (const auto it = kRaw.find(family); it != kRaw.end())
        return player + it->second + index + sign;
    if (family == "hat")
        return player + "Joystick Hat " + spaced(std::string(1, char(std::toupper(value[0]))) + value.substr(1));
    if (family == "mouse")
        return value == "left" ? "Left Mouse Button" : value == "right" ? "Right Mouse Button" : "Middle Mouse Button";
    if (family == "wheel")
        return value == "up" ? "Mouse Wheel Up" : "Mouse Wheel Down";
    if (family == "motion") {
        if (index == "x")
            return direction > 0 ? "Mouse Right" : direction < 0 ? "Mouse Left" : "Mouse Left and Right";
        if (index == "y")
            return direction > 0 ? "Mouse Down" : direction < 0 ? "Mouse Up" : "Mouse Up and Down";
    }
    return token;
}

} // namespace reluva::input
