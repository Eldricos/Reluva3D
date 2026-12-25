// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/compressed.h"

#include <array>
#include <limits>
#include <memory>

// The decoders' own code, here only: stb_vorbis is a single source file,
// dr_flac a header whose implementation one file includes.
#include "stb_vorbis.c"
#define DR_FLAC_IMPLEMENTATION
#include "dr_flac.h"

namespace reluva::audio {

Error decodeVorbis(const std::vector<uint8_t> &data, Sound &out, size_t mostFrames) {
    out = Sound{};
    out.format = kFormatVorbis;
    if (data.size() > size_t(std::numeric_limits<int>::max()))
        return Error::fail("too large an Ogg Vorbis file");
    int error = 0;
    const std::unique_ptr<stb_vorbis, decltype(&stb_vorbis_close)> file(
        stb_vorbis_open_memory(data.data(), int(data.size()), &error, nullptr), stb_vorbis_close);
    if (!file)
        return Error::fail("not an Ogg Vorbis file, or a broken one");
    const stb_vorbis_info info = stb_vorbis_get_info(file.get());
    out.channels = info.channels;
    out.rate = int(info.sample_rate);
    // More than a packet's frames, three quarters of a block of 8192 at most, so that each call gives a whole one.
    std::vector<int16_t> packet(8192 * size_t(info.channels));
    while (const int frames =
               stb_vorbis_get_frame_short_interleaved(file.get(), info.channels, packet.data(), int(packet.size()))) {
        if (out.frames() + size_t(frames) > mostFrames)
            return Error::fail(kTooLong);
        out.samples.insert(out.samples.end(), packet.begin(), packet.begin() + frames * info.channels);
    }
    return Error::success();
}

Error decodeFlac(const std::vector<uint8_t> &data, Sound &out, size_t mostFrames) {
    out = Sound{};
    out.format = kFormatFlac;
    const std::unique_ptr<drflac, decltype(&drflac_close)> file(drflac_open_memory(data.data(), data.size(), nullptr),
                                                                drflac_close);
    if (!file || file->channels == 0)
        return Error::fail("not a FLAC file, or a broken one");
    out.channels = file->channels;
    out.rate = int(file->sampleRate);
    std::array<int16_t, 4096 * 2> block;
    const drflac_uint64 room = block.size() / file->channels;
    while (const drflac_uint64 frames = drflac_read_pcm_frames_s16(file.get(), room, block.data())) {
        if (out.frames() + size_t(frames) > mostFrames)
            return Error::fail(kTooLong);
        out.samples.insert(out.samples.end(), block.begin(), block.begin() + std::ptrdiff_t(frames * file->channels));
    }
    return Error::success();
}

} // namespace reluva::audio
