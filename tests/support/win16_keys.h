// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A player of a hosted 16-bit program, for tests of what its keys give it.

#include "emulation/x86/win16_bindings.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/**
 * Someone at the keyboard, mouse and controller, and what the program was
 * given: "+10" for a key pressed (in hex), "-b1" for a button let go, "-12s"
 * for Alt after a shortcut that wasn't the program's.
 */
struct KeyPlayer {
    explicit KeyPlayer(const std::vector<x86::Win16Control> &controls,
                       const std::map<std::string, std::string> &settings = {})
        : bindings(controls, settings) {
        bindings.key = [this](uint8_t key, uint8_t scan, bool down, bool inShortcut) {
            char text[8];
            std::snprintf(text, sizeof text, "%c%02x%s ", down ? '+' : '-', key, inShortcut ? "s" : "");
            got += text;
            CHECK(scan != 0);
        };
        bindings.button = [this](int button, bool down) {
            got += std::string(down ? "+" : "-") + "b" + std::to_string(button) + " ";
        };
    }
    void key(uint32_t k, bool down, uint16_t mods = 0, bool repeat = false) {
        bindings.event(
            {.type = down ? EventType::kKeyDown : EventType::kKeyUp, .key = k, .mods = mods, .repeat = repeat}, plain,
            now);
    }
    void mouse(MouseButton b, bool down) {
        bindings.event({.type = down ? EventType::kMouseDown : EventType::kMouseUp, .button = b}, plain, now);
    }
    /** What it was given, after some time. */
    std::string after(uint64_t ms = 0) {
        now += ms;
        bindings.update(hasPad ? &pad : nullptr, plain, now);
        return std::exchange(got, {});
    }

    x86::Win16Bindings bindings;
    std::string got;
    uint64_t now = 1000;
    bool plain = false;
    bool hasPad = false;
    GamepadState pad;
};

} // namespace reluva::test
