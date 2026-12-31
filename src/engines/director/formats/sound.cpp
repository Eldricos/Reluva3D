// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/formats/sound.h"

#include "engines/director/formats/chunk_reader.h"

namespace reluva::director {

Error readSound(std::span<const uint8_t> header, std::span<const uint8_t> samples, audio::Sound &out) {
    const auto number = [&](size_t at) {
        ChunkReader reader(header);
        reader.seek(at);
        return reader.u32();
    };
    const uint32_t size = number(4);
    const uint32_t frames = number(36);
    const uint32_t rate = number(44);
    const uint32_t bits = number(68);
    const uint32_t channels = number(76);
    if ((bits != 8 && bits != 16) || (channels != 1 && channels != 2) || rate == 0 || rate > 192000)
        return Error::fail("is in a form that isn't read");
    if (samples.size() != size || size != uint64_t(frames) * channels * (bits / 8))
        return Error::fail("is damaged");
    out = {};
    out.rate = int(rate);
    out.channels = int(channels);
    out.sourceBits = int(bits);
    out.samples.reserve(size_t(frames) * channels);
    ChunkReader reader(samples);
    while (reader.left() > 0)
        out.samples.push_back(bits == 16 ? reader.s16() : int16_t((reader.byte() - 128) * 256));
    return Error::success();
}

} // namespace reluva::director
