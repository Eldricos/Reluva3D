// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "tests/common/data/tone440_mp3.h"

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <vector>

namespace reluva::test {

/** The tone of tone440_mp3.h, its frames as they are. */
inline std::vector<uint8_t> mp3Tone() {
    return {std::begin(kTone440Mp3), std::end(kTone440Mp3)};
}

/**
 * The tone's format as an MPEGLAYER3WAVEFORMAT (mmreg.h): 22,050 Hz mono
 * at 32 kbit/s, a frame of 72 x 32000 / 22050 bytes, without its padding,
 * to a block.
 */
inline std::vector<uint8_t> mp3ToneFormat() {
    std::vector<uint8_t> b;
    const auto put = [&b](uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i)
            b.push_back(uint8_t(v >> (8 * i)));
    };
    put(0x55, 2);
    put(1, 2);
    put(22050, 4);
    put(4000, 4);
    put(1, 2);  // nBlockAlign
    put(0, 2);  // wBitsPerSample
    put(12, 2); // cbSize
    put(1, 2);  // MPEGLAYER3_ID_MPEG
    put(0, 4);  // MPEGLAYER3_FLAG_PADDING_ISO
    put(104, 2);
    put(1, 2);
    put(0, 2);
    return b;
}

/** The tone as a WAVE file of MP3. */
inline std::vector<uint8_t> mp3ToneWave() {
    const std::vector<uint8_t> format = mp3ToneFormat();
    const std::vector<uint8_t> data = mp3Tone();
    std::vector<uint8_t> b;
    const auto put = [&b](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            b.push_back(uint8_t(v >> (8 * i)));
    };
    const auto tag = [&b](const char *t) { b.insert(b.end(), t, t + 4); };
    tag("RIFF");
    put(uint32_t(4 + 8 + format.size() + 8 + data.size() + (data.size() & 1)));
    tag("WAVE");
    tag("fmt ");
    put(uint32_t(format.size()));
    b.insert(b.end(), format.begin(), format.end());
    tag("data");
    put(uint32_t(data.size()));
    b.insert(b.end(), data.begin(), data.end());
    if (data.size() & 1)
        b.push_back(0);
    return b;
}

} // namespace reluva::test
