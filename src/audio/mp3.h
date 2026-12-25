// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace reluva::audio {

/**
 * An MP3 file (MPEG-1, 2 or 2.5, layers I-III), decoded with minimp3
 * (third_party/minimp3). An ID3v2 tag at the start is skipped. Fails if the
 * data holds no MP3 frames, or if the sample rate or channel count changes
 * partway.
 */
Error decodeMp3(const std::vector<uint8_t> &data, Sound &out);

/**
 * Whether a sample rate is MPEG audio's: MPEG-1's (ISO/IEC 11172-3), the
 * lower ones of MPEG-2 (ISO/IEC 13818-3), or MPEG 2.5's, which halve those.
 */
bool isMpegRate(int rate);
/** The samples a Layer III frame holds for each channel at a rate: 1152 for MPEG-1, 576 below. */
int mpegFrameSamples(int rate);

/**
 * MP3 decoded as it comes, in pieces of any size, for a stream that hands
 * it over a buffer at a time (docs/common/audio/mp3.md). A frame is decoded
 * once it's whole, with the bit reservoir and the filters' state carried
 * from one to the next, so the pieces of a stream give what decodeMp3 gives
 * for the whole of it. Free-format frames (no bitrate in the header) aren't
 * found.
 */
class Mp3Stream {
public:
    Mp3Stream();
    ~Mp3Stream();
    Mp3Stream(const Mp3Stream &) = delete;
    Mp3Stream &operator=(const Mp3Stream &) = delete;

    /** Adds bytes; the samples of the frames now whole go on the end of `out`, interleaved. */
    void feed(std::span<const uint8_t> data, std::vector<int16_t> &out);
    /** The stream's end: what's kept that is a frame is decoded into `out`, and the rest dropped. */
    void finish(std::vector<int16_t> &out);
    /** Back to the start of a stream, with nothing kept. */
    void reset();
    /** The first frame's, which the rest have to match (a frame that doesn't is decoded but not given); 0 before it. */
    ///@{
    int rate() const { return _rate; }
    int channels() const { return _channels; }
    ///@}
    /** Bytes kept for a frame not whole yet, or for the header after it. */
    size_t kept() const { return _bytes.size() - _at; }

private:
    void decode(bool end, std::vector<int16_t> &out);

    struct Decoder; // minimp3's state, which only mp3.cpp knows
    std::unique_ptr<Decoder> _decoder;
    std::vector<uint8_t> _bytes;
    size_t _at = 0;          // where in _bytes the next frame is looked for
    uint8_t _last[4] = {};   // the last frame's header
    bool _following = false; // whether the next frame may follow it without its own next header checked
    int _rate = 0;
    int _channels = 0;
};

} // namespace reluva::audio
