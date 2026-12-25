// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 1 to 3's high scores. See
// docs/engines/keen/formats/vorticons-saves.md.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::keen::vorticons {

/** The best scores, from the top. */
struct Scores {
    static constexpr size_t kCount = 7;
    static constexpr size_t kLongestName = 12;

    /** One player's. */
    struct Entry {
        int32_t score = 0;
        std::string name;
        std::array<bool, 4> parts = {}; ///< As Progress has them.
        int16_t cities = 0;             ///< How many were saved.
    };
    std::array<Entry, kCount> entries;

    /** Which place a score takes, below any that's as high; kCount for none. */
    size_t placeOf(int32_t score) const;
    /** Puts one there, and the rest down by one. */
    void insert(size_t place, Entry entry);

    /** How many bytes the file is. */
    static constexpr size_t kSize = 204;
    /** As the original's file has them, with a number for each that's always 0. */
    std::vector<uint8_t> save() const;
    /** False if `file` isn't kSize long, or one less, as episode 3 writes it. */
    static bool load(std::span<const uint8_t> file, Scores &out);
};

} // namespace reluva::keen::vorticons
