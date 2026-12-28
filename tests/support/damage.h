// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Damaged copies of a good file, to see that its reader comes to no harm.

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <random>
#include <vector>

namespace reluva::test {

/**
 * Hands `use` a damaged copy of `file` `count` times: one to four of its
 * bytes changed, and every eighth cut short; the same ones each run. A
 * reader may refuse one or make what it can of it, but not crash, hang or
 * use up the memory (best seen in a build with the sanitizers).
 */
template<typename Use>
void eachDamaged(const std::vector<uint8_t> &file, int count, Use &&use) {
    std::mt19937 random(4711);
    for (int i = 0; i < count && !file.empty(); ++i) {
        std::vector<uint8_t> copy = file;
        for (uint32_t n = random() % 4 + 1; n > 0; --n) {
            constexpr uint8_t kLikely[] = {0, 1, 0x7f, 0x80, 0xfe, 0xff};
            const size_t at = random() % copy.size();
            const uint32_t to = random();
            copy[at] = to & 0x100 ? uint8_t(to) : kLikely[(to >> 9) % std::size(kLikely)];
        }
        if (i % 8 == 7)
            copy.resize(random() % copy.size());
        use(copy);
    }
}

} // namespace reluva::test
