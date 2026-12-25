// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// WAV files, for the commands that save sounds.

#pragma once

#include "common/bytes.h"
#include "common/stream.h"
#include "common/types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva::noid {

/** 16-bit samples as a WAV file; with two channels, a left and a right one by turns. */
inline std::vector<uint8_t> toWav(std::span<const int16_t> samples, int rate, int channels = 1) {
    MemoryWriteStream out;
    const uint32_t size = uint32_t(samples.size() * 2);
    out.writeUint32LE(tagLE('R', 'I', 'F', 'F'));
    out.writeUint32LE(36 + size);
    out.writeUint32LE(tagLE('W', 'A', 'V', 'E'));
    out.writeUint32LE(tagLE('f', 'm', 't', ' '));
    out.writeUint32LE(16);
    out.writeUint16LE(1); // PCM
    out.writeUint16LE(uint16_t(channels));
    out.writeUint32LE(uint32_t(rate));
    out.writeUint32LE(uint32_t(rate * channels * 2));
    out.writeUint16LE(uint16_t(channels * 2));
    out.writeUint16LE(16);
    out.writeUint32LE(tagLE('d', 'a', 't', 'a'));
    out.writeUint32LE(size);
    for (const int16_t s : samples)
        out.writeUint16LE(uint16_t(s));
    return out.data();
}

} // namespace reluva::noid
