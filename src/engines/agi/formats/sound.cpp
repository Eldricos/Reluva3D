// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Reading a sound resource (docs/engines/agi/games/mumg/formats/sound.md).

#include "engines/agi/formats/sound.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::agi {

namespace {

constexpr size_t kNoteSize = 5;
constexpr uint16_t kPartEnd = 0xffff;

// The PCjr's and the Tandy 1000's sound chip (TI SN76496) counts at a
// 32nd of its clock, 3.579545 MHz.
constexpr double kChipCounts = 3579545.0 / 32;

} // namespace

double Note::frequency() const {
    return pitch == 0 ? 0 : kChipCounts / pitch;
}

uint32_t Sound::duration() const {
    uint32_t longest = 0;
    for (const auto &part : parts) {
        uint32_t ticks = 0;
        for (const Note &note : part)
            ticks += note.duration;
        longest = std::max(longest, ticks);
    }
    return longest;
}

Error parseSound(std::span<const uint8_t> resource, Sound &out) {
    out = {};
    const Error cutShort = Error::fail("the sound is cut short");
    if (resource.size() < out.parts.size() * 2)
        return cutShort;
    for (size_t i = 0; i < out.parts.size(); ++i) {
        size_t at = readLE16(&resource[i * 2]);
        for (;; at += kNoteSize) {
            if (at + 2 > resource.size())
                return cutShort;
            const uint16_t duration = readLE16(&resource[at]);
            if (duration == kPartEnd)
                break;
            if (at + kNoteSize > resource.size())
                return cutShort;
            // The last three bytes are what the chip is sent, their high bits
            // naming the part: the second's first, then the first's (0x8030).
            const uint8_t high = resource[at + 2] & 0x3f;
            const uint8_t low = resource[at + 3] & 0xf;
            Note note;
            note.duration = duration;
            note.pitch = i == kNoisePart ? low & 7 : uint16_t(high << 4 | low);
            note.attenuation = resource[at + 4] & 0xf;
            out.parts[i].push_back(note);
        }
        out.size = std::max(out.size, at + 2);
    }
    return Error::success();
}

} // namespace reluva::agi
