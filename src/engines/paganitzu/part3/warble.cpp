// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/part3/warble.h"

#include "common/random.h"

#include <cstdint>

namespace reluva::paganitzu::part3 {

// 0x20cc and 0x21ce in the game program's 0bc7, and 0x5f8f and 0x6095 in the ending's
std::vector<Beep> warble(bool highFirst, std::mt19937 &random) {
    constexpr int kPairs = 40;
    constexpr float kTicks = .05F;
    std::vector<Beep> beeps;
    const auto add = [&](int lowest, uint32_t range) {
        beeps.push_back({lowest + int(random::below(random, range)), kTicks});
    };
    for (const bool high : {highFirst, !highFirst})
        for (int i = 0; i < kPairs; ++i) {
            add(high ? 140 : 40, high ? 100 : 5);
            add(high ? 350 : 100, 100);
        }
    return beeps;
}

} // namespace reluva::paganitzu::part3
