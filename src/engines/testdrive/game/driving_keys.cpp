// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/driving_keys.h"

#include "common/events.h"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>

namespace reluva::testdrive {

namespace {

/** Which way a key steers and drives. */
struct Way {
    int right; ///< Or left, below 0.
    int forwards;
};

std::optional<Way> wayOf(uint32_t key) {
    switch (key) {
    case key::kUp:
    case key::kKp0 + 8:
        return Way{0, 1};
    case key::kPageUp:
    case key::kKp0 + 9:
        return Way{1, 1};
    case key::kRight:
    case key::kKp0 + 6:
        return Way{1, 0};
    case key::kPageDown:
    case key::kKp0 + 3:
        return Way{1, -1};
    case key::kDown:
    case key::kKp0 + 2:
        return Way{0, -1};
    case key::kEnd:
    case key::kKp0 + 1:
        return Way{-1, -1};
    case key::kLeft:
    case key::kKp0 + 4:
        return Way{-1, 0};
    case key::kHome:
    case key::kKp0 + 7:
        return Way{-1, 1};
    default:
        return {};
    }
}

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

void DrivingKeys::press(uint32_t key, bool withControl) {
    constexpr std::array kDigitDirections = {0, 6, 5, 4, 7, 0, 3, 8, 1, 2}; // DS:0x63c4
    constexpr int kUpAGear = 1;
    constexpr int kDownAGear = 5;
    if (wayOf(key)) {
        _held.push_back(key);
        _count.push_back(key);
        return;
    }
    if (!isTyped(key))
        return;
    _typed = {};
    if (withControl && key >= 'a' && key <= 'z') {
        constexpr uint16_t kControl = 0xff1f;
        _typed.strayKey = dosKey(key) & kControl;
        return;
    }
    if (key == key::kEscape)
        _typed.leave = true;
    else if (key == 'a')
        _typed = {.direction = kUpAGear, .button = true};
    else if (key == 'z')
        _typed = {.direction = kDownAGear, .button = true};
    else if (key >= '0' && key <= '9')
        _typed = {.direction = kDigitDirections[key - '0'], .button = true};
    else if (key == 'd')
        _typed.showLever = true;
    else if (key == 'o')
        _typed.switchLever = true;
    if (!_typed.button && key < key::kDelete)
        _typed.strayKey = dosKey(key);
}

void DrivingKeys::repeat(uint32_t key) {
    if (wayOf(key) && std::ranges::find(_held, key) == _held.end())
        press(key);
}

void DrivingKeys::release(uint32_t key) {
    std::erase(_held, key);
}

void DrivingKeys::releaseAll() {
    _held.clear();
    endStep();
}

Controls DrivingKeys::controls() const {
    Controls controls = _typed;
    if (!controls.button)
        controls.direction = direction();
    return controls;
}

void DrivingKeys::endStep() {
    _count = _held;
    _typed = {};
}

bool DrivingKeys::isTyped(uint32_t key) {
    return (key != key::kUnknown && key < key::kDelete) || (key >= key::kKpEnter && key <= key::kKpDivide);
}

int DrivingKeys::direction() const {
    constexpr int kDirections[3][3] = {{6, 5, 4}, {7, 0, 3}, {8, 1, 2}};
    int right = 0;
    int forwards = 0;
    for (const uint32_t key : _count)
        if (const std::optional<Way> way = wayOf(key)) {
            right += way->right;
            forwards += way->forwards;
        }
    return kDirections[std::clamp(forwards, -1, 1) + 1][std::clamp(right, -1, 1) + 1];
}

} // namespace reluva::testdrive
