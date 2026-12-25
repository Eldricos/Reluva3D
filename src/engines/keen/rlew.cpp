// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/rlew.h"

#include "common/bytes.h"

namespace reluva::keen {

Error unpackRlew(std::span<const uint8_t> packed, uint16_t mark, size_t words, std::vector<uint16_t> &out,
                 size_t &used) {
    constexpr size_t kRunBytes = 6;
    out.clear();
    used = 0;
    while (out.size() < words) {
        if (packed.size() - used < 2)
            return Error::fail("a level's data ends too soon");
        const uint16_t word = readLE16(&packed[used]);
        if (word != mark) {
            out.push_back(word);
            used += 2;
            continue;
        }
        if (packed.size() - used < kRunBytes)
            return Error::fail("a level's data ends too soon");
        const size_t count = readLE16(&packed[used + 2]);
        if (count > words - out.size())
            return Error::fail("a level's data doesn't fit the level");
        out.insert(out.end(), count, readLE16(&packed[used + 4]));
        used += kRunBytes;
    }
    return Error::success();
}

std::vector<uint8_t> packRlew(std::span<const uint16_t> words, uint16_t mark) {
    constexpr size_t kShortestRun = 4;
    constexpr size_t kLongestRun = 0xffff;
    std::vector<uint8_t> packed;
    const auto put = [&packed](size_t word) {
        packed.push_back(uint8_t(word));
        packed.push_back(uint8_t(word >> 8));
    };
    for (size_t at = 0; at < words.size();) {
        const uint16_t word = words[at];
        size_t count = 1;
        while (at + count < words.size() && words[at + count] == word && count < kLongestRun)
            ++count;
        if (count >= kShortestRun || word == mark) {
            put(mark);
            put(count);
            put(word);
        } else {
            for (size_t i = 0; i < count; ++i)
                put(word);
        }
        at += count;
    }
    return packed;
}

} // namespace reluva::keen
