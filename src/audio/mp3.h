// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "audio/stream.h"
#include "common/types.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace reluva::audio {

/**
 * An MP3 file (MPEG-1, 2 or 2.5, layers I-III), decoded with minimp3
 * (third_party/minimp3). An ID3v2 tag at the start is skipped. Fails if the
 * data holds no MP3 frames or more than `mostFrames` of sound, or if the
 * sample rate or channel count changes partway.
 */
Error decodeMp3(const std::vector<uint8_t> &data, Sound &out, size_t mostFrames = kAnyLength);

/**
 * The same file decoded as it plays, a frame (some 26 ms) at a time: for
 * music, which takes a quarter of a second and tens of megabytes to decode
 * whole. It ends where the sample rate or channel count changes, if they do.
 */
class Mp3Stream : public Stream {
public:
    /**
     * `loop`: over and over, until stopped. `startSeconds`: where to start;
     * past the end, it has ended already, or starts at the beginning if it
     * loops. Fails if there are no MP3 frames.
     */
    static Error open(std::shared_ptr<const std::vector<uint8_t>> data, bool loop, double startSeconds,
                      std::shared_ptr<Mp3Stream> &out);
    ~Mp3Stream() override;

    int read(int16_t *out, int samples) override;
    bool stereo() const override;
    int rate() const override;
    bool ended() const override;

private:
    struct Decoder;
    explicit Mp3Stream(std::unique_ptr<Decoder> decoder);
    std::unique_ptr<Decoder> _decoder;
};

} // namespace reluva::audio
