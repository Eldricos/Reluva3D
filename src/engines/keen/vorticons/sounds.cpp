// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/sounds.h"

#include "audio/pc_speaker.h"
#include "common/bytes.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace reluva::keen::vorticons {

namespace {

constexpr size_t kEntry = 16;
constexpr std::array<uint8_t, 4> kTag = {'S', 'N', 'D', 0};
constexpr uint16_t kEnd = 0xffff;
const char *const kUnused = "__UnNamed__";
// The game has the timer interrupt it every 8192 clocks, 145.7 times a
// second, and gives the speaker a note each time (0xbe99, 0xbf97).
constexpr audio::SpeakerTiming kTiming{8192, true};

} // namespace

Error readSounds(std::span<const uint8_t> data, std::vector<SoundEffect> &out) {
    out.clear();
    if (data.size() < kEntry || !std::equal(kTag.begin(), kTag.end(), data.begin()))
        return Error::fail("they don't start as sounds do");
    const size_t size = readLE16(&data[4]);
    const size_t count = readLE16(&data[6]);
    if (size > data.size() || (count + 1) * kEntry > size)
        return Error::fail("they end too soon");
    data = data.first(size);
    for (size_t i = 1; i <= count; ++i) {
        const auto entry = data.subspan(i * kEntry, kEntry);
        const auto name = entry.subspan(4);
        SoundEffect &effect = out.emplace_back();
        effect.name.assign(name.begin(), std::find(name.begin(), name.end(), uint8_t(0)));
        effect.priority = entry[2];
        for (size_t at = readLE16(entry.data());; at += 2) {
            if (at + 2 > data.size())
                return Error::fail("sound " + std::to_string(i) + " has no end");
            const uint16_t divisor = readLE16(&data[at]);
            if (divisor == kEnd)
                break;
            effect.divisors.push_back(divisor);
        }
    }
    while (!out.empty() && out.back().name == kUnused)
        out.pop_back();
    return Error::success();
}

audio::Sound toSound(const SoundEffect &effect, int rate) {
    return audio::speakerSound(effect.divisors, kTiming, rate);
}

} // namespace reluva::keen::vorticons
