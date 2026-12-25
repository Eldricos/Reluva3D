// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace reluva::keen::galaxy {

class Canvas;
struct Game;

/** The best scores, from the top. */
struct Scores {
    static constexpr size_t kCount = 8;

    /** One player's. */
    struct Entry {
        std::string name;
        int32_t score = 0;
        uint16_t rescued = 0;
    };
    std::array<Entry, kCount> entries;

    /** Which place a score takes, below any that's as good; kCount for none. */
    size_t placeOf(const Entry &entry) const;
    /** Puts one there, and the rest down by one. */
    void insert(size_t place, Entry entry);

    /** How many bytes the program has them in. */
    static constexpr size_t kSize = 512;
    /** As the settings' file has them. */
    std::array<uint8_t, kSize> save() const;
    /** Those that a file has. */
    static Scores load(std::span<const uint8_t> bytes);
};

/** Writes them over the level that's made for them. */
void drawScores(const Scores &scores, Canvas &canvas);
/** Puts the player's among them if it's good enough, and asks for a name. */
void enterScore(Game &game);

} // namespace reluva::keen::galaxy
