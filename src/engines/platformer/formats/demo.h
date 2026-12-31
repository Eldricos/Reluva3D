// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::platformer {

/** A game's folder of demos, played on its title screen. */
constexpr const char *kDemosFolder = "demos";

/** The longest demo read, in ticks: ten minutes. */
constexpr int kMaxDemoTicks = 10 * 60 * 60;

/** The player's controls held in a tick of a demo, DemoPress bits. */
using DemoTick = uint16_t;

/** One control's bit in a DemoTick. */
enum DemoPress : uint16_t {
    kPressLeft = 1,
    kPressRight = 2,
    kPressUp = 4,
    kPressDown = 8,
    kPressJump = 16,
    kPressPogo = 32,
    kPressShoot = 64,
    kPressWeapon = 128,
    kPressItem = 256,
    kPressNextItem = 512,
};

/**
 * A recorded demo: a level, played from its start (or a spot of its own)
 * at a difficulty, and the controls held in each tick
 * (docs/engines/platformer/formats/demo.md).
 */
struct Demo {
    std::string level;   // its file in its episode's folder of levels
    std::string episode; // the episode's id; empty: the game's first, or a game without episodes
    int skill = 1;
    bool fromSpot = false; // started at (startX, startY), the world's units, not the level's start
    int startX = 0;
    int startY = 0;
    std::vector<DemoTick> ticks; // a tick each

    /** Equal when every field is. */
    bool operator==(const Demo &) const = default;
};

/** Reads a demo. @return An error naming the line at fault. */
Error parseDemo(std::string_view text, Demo &out);

/** A demo as parseDemo reads it back: its presses as runs of ticks the same. */
std::string writeDemo(const Demo &demo);

/** The demos in a game's demos/ folder that can be used (.txt, plainFileName), sorted. */
std::vector<std::string> demoFiles(const std::filesystem::path &gameDir);

} // namespace reluva::platformer
