// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/compressed.h"

// dr_flac's own code, here only: a header whose implementation one file
// includes.
#define DR_FLAC_IMPLEMENTATION
#include "dr_flac.h"

namespace reluva::audio {

Error decodeFlac(const std::vector<uint8_t> &data, Sound &out) {
    out = Sound{};
    out.format = kFormatFlac;
    unsigned int channels = 0;
    unsigned int rate = 0;
    drflac_uint64 frames = 0;
    drflac_int16 *pcm =
        drflac_open_memory_and_read_pcm_frames_s16(data.data(), data.size(), &channels, &rate, &frames, nullptr);
    if (!pcm || channels == 0)
        return Error::fail("not a FLAC file, or a broken one");
    out.channels = int(channels);
    out.rate = int(rate);
    out.samples.assign(pcm, pcm + size_t(frames) * channels);
    drflac_free(pcm, nullptr);
    return Error::success();
}

} // namespace reluva::audio
