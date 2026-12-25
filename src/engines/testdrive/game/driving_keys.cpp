// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/driving_keys.h"

#include "common/events.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace reluva::testdrive {

namespace {

// What DOS says of a key without Shift, for those the game has no use for:
// where it is on an American keyboard, and its letter.
uint16_t dosKey(uint32_t key) {
    struct Row {
        std::string_view keys;
        int first;
    };
    constexpr std::array<Row, 4> kRows = {{{"\x1b"
                                            "1234567890-=\b\t",
                                            0x01},
                                           {"qwertyuiop[]\r", 0x10},
                                           {"asdfghjkl;'`", 0x1e},
                                           {"\\zxcvbnm,./", 0x2b}}};
    constexpr int kSpaceBar = 0x39;
    if (key == key::kSpace)
        return kSpaceBar << 8 | key::kSpace;
    for (const Row &row : kRows)
        if (const size_t at = row.keys.find(char(key)); at != std::string_view::npos)
            return uint16_t((row.first + int(at)) << 8 | key);
    return 0;
}

} // namespace

void DrivingKeys::press(const Input &input) {
    constexpr std::array kDigitDirections = {0, 6, 5, 4, 7, 0, 3, 8, 1, 2}; // DS:0x63c4
    constexpr int kUpAGear = 1;
    constexpr int kDownAGear = 5;
    if (isDirection(input.act) || input.act == Act::kGearLever) {
        std::erase(_held, input.act);
        _held.push_back(input.act);
        _count.push_back(input.act);
        return;
    }
    if (!isTyped(input))
        return;
    const uint32_t key = input.event.key;
    const bool withControl = (input.event.mods & keymod::kCtrl) != 0;
    _typed = {};
    switch (input.act) {
    case Act::kGearUp:
        _typed = {.direction = kUpAGear, .button = true};
        return;
    case Act::kGearDown:
        _typed = {.direction = kDownAGear, .button = true};
        return;
    case Act::kLeave:
        _typed.leave = true;
        break;
    case Act::kShowLever:
        _typed.showLever = true;
        break;
    case Act::kSwitchLever:
        _typed.switchLever = true;
        break;
    case Act::kNone:
        // The numbers that aren't a gear up or down push the lever sideways, or only the clutch.
        if (!withControl && key >= '0' && key <= '9') {
            _typed = {.direction = kDigitDirections[key - '0'], .button = true};
            return;
        }
        break;
    default:
        break;
    }
    if (key < key::kDelete)
        _typed.strayKey = dosKey(key);
    constexpr uint16_t kControl = 0xff1f;
    if (withControl && key >= 'a' && key <= 'z')
        _typed.strayKey &= kControl;
}

void DrivingKeys::release(Act act) {
    std::erase(_held, act);
}

void DrivingKeys::releaseAll() {
    _held.clear();
    endStep();
}

Controls DrivingKeys::controls(int turn) const {
    Controls controls = _typed;
    if (controls.button)
        return controls;
    controls.button = std::ranges::find(_count, Act::kGearLever) != _count.end();
    controls.direction = direction(controls.button ? 0 : turn);
    return controls;
}

void DrivingKeys::endStep() {
    _count = _held;
    _typed = {};
}

bool DrivingKeys::isTyped(const Input &input) {
    if (input.act != Act::kNone)
        return !isDirection(input.act);
    const uint32_t key = input.event.key;
    return input.event.type == EventType::kKeyDown &&
           ((key != key::kUnknown && key < key::kDelete) || (key >= key::kKpEnter && key <= key::kKpDivide));
}

int DrivingKeys::direction(int turn) const {
    constexpr int kDirections[3][3] = {{6, 5, 4}, {7, 0, 3}, {8, 1, 2}};
    const auto counts = [&](Act act) { return std::ranges::find(_count, act) != _count.end() ? 1 : 0; };
    const int right = counts(Act::kSteerRight) - counts(Act::kSteerLeft);
    const int forwards = counts(Act::kAccelerate) - counts(Act::kBrake);
    return kDirections[forwards + 1][(right != 0 ? right : turn) + 1];
}

} // namespace reluva::testdrive
