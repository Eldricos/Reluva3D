// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// stb_vorbis's decoder, whose code only compressed.cpp has.
struct stb_vorbis; // NOLINT(readability-identifier-naming): stb_vorbis's own name

namespace reluva::audio {

/**
 * An Ogg Vorbis file, decoded with stb_vorbis (third_party/stb) to 16-bit
 * samples. Fails if it isn't one, or can't be decoded.
 */
Error decodeVorbis(const std::vector<uint8_t> &data, Sound &out);

/**
 * An Ogg Vorbis stream decoded as it's read, with stb_vorbis, to 16-bit
 * samples interleaved by channel: for a player that asks for a little at
 * a time, and goes back to the start to loop.
 */
class VorbisStream {
public:
    VorbisStream() = default;
    ~VorbisStream();
    VorbisStream(const VorbisStream &) = delete;
    VorbisStream &operator=(const VorbisStream &) = delete;

    /** Opens `data`, which it keeps. Fails if it isn't Ogg Vorbis, or can't be decoded. */
    Error open(std::vector<uint8_t> data);
    /** Its channels, once open; 0 before. */
    int channels() const { return _channels; }
    /** Its rate, in Hz, once open; 0 before. */
    int rate() const { return _rate; }
    /** The stream's length in frames (a sample of each channel), by its last page's position. */
    uint64_t frames() const;
    /**
     * Up to `frames` frames into `out`, which has room for that many;
     * fewer only at the end.
     * @return How many; 0 at the end, or if it isn't open.
     */
    size_t read(int16_t *out, size_t frames);
    /** Back to its first frame; false if it isn't open, or couldn't. */
    bool rewind();

private:
    std::vector<uint8_t> _data;
    stb_vorbis *_decoder = nullptr;
    int _channels = 0;
    int _rate = 0;
};

/**
 * A FLAC file, decoded with dr_flac (third_party/dr_flac) to 16-bit
 * samples, deeper ones cut down. Fails if it isn't one, or can't be
 * decoded.
 */
Error decodeFlac(const std::vector<uint8_t> &data, Sound &out);

} // namespace reluva::audio
