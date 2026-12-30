// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/surfacethunder/formats/sound.h"

#include "common/bytes.h"

#include <string>

namespace reluva::surfacethunder {

Error parseSound(const std::vector<uint8_t> &bytes, audio::Sound &out) {
    out = {};
    if (bytes.size() < kSoundHeader || readLE32(bytes.data() + 4) != kSoundMark)
        return Error::fail("not a .mgSnd or .mgMusic file");
    const uint32_t size = readLE32(bytes.data() + 0x0c);
    const uint32_t rate = readLE32(bytes.data() + 0x10);
    const uint32_t channels = readLE32(bytes.data() + 0x14);
    const uint32_t bits = readLE32(bytes.data() + 0x18);
    if ((channels != 1 && channels != 2) || (bits != 8 && bits != 16) || rate == 0 || rate > 192000)
        return Error::fail(std::to_string(rate) + " Hz, " + std::to_string(channels) + " channels of " +
                           std::to_string(bits) + "-bit samples: not a kind seen");
    if (size > bytes.size() - kSoundHeader)
        return Error::fail("cut short: it says " + std::to_string(size) + " bytes of samples");
    out.rate = int(rate);
    out.channels = int(channels);
    out.format = 1;
    out.sourceBits = int(bits);
    const uint8_t *p = bytes.data() + kSoundHeader;
    // 8-bit samples are unsigned around 0x80, as in a WAV file: the two
    // such sounds centre there.
    if (bits == 8) {
        out.samples.resize(size);
        for (uint32_t i = 0; i < size; ++i)
            out.samples[i] = int16_t((int(p[i]) - 0x80) << 8);
    } else {
        out.samples.resize(size / 2);
        for (size_t i = 0; i < out.samples.size(); ++i)
            out.samples[i] = int16_t(readLE16(p + 2 * i));
    }
    // A part frame short of the last channel would play on the wrong side.
    out.samples.resize(out.frames() * channels);
    return Error::success();
}

} // namespace reluva::surfacethunder
