// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/compressed.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <utility>

// The decoders' own code, here only: stb_vorbis is a single source file,
// dr_flac a header whose implementation one file includes.
#include "stb_vorbis.c"
#define DR_FLAC_IMPLEMENTATION
#include "dr_flac.h"

namespace reluva::audio {

Error decodeVorbis(const std::vector<uint8_t> &data, Sound &out) {
    out = Sound{};
    out.format = kFormatVorbis;
    if (data.size() > size_t(std::numeric_limits<int>::max()))
        return Error::fail("too large an Ogg Vorbis file");
    int channels = 0;
    int rate = 0;
    short *pcm = nullptr;
    const int frames = stb_vorbis_decode_memory(data.data(), int(data.size()), &channels, &rate, &pcm);
    if (frames < 0 || !pcm || channels <= 0)
        return Error::fail("not an Ogg Vorbis file, or a broken one");
    out.channels = channels;
    out.rate = rate;
    out.samples.assign(pcm, pcm + size_t(frames) * size_t(channels));
    std::free(pcm); // stb_vorbis's malloc
    return Error::success();
}

VorbisStream::~VorbisStream() {
    if (_decoder)
        stb_vorbis_close(_decoder);
}

Error VorbisStream::open(std::vector<uint8_t> data) {
    if (_decoder)
        stb_vorbis_close(_decoder);
    _decoder = nullptr;
    _channels = _rate = 0;
    if (data.size() > size_t(std::numeric_limits<int>::max()))
        return Error::fail("too large an Ogg Vorbis file");
    _data = std::move(data);
    int error = 0;
    _decoder = stb_vorbis_open_memory(_data.data(), int(_data.size()), &error, nullptr);
    if (!_decoder)
        return Error::fail("not an Ogg Vorbis file, or a broken one");
    const stb_vorbis_info info = stb_vorbis_get_info(_decoder);
    if (info.channels <= 0) {
        stb_vorbis_close(_decoder);
        _decoder = nullptr;
        return Error::fail("an Ogg Vorbis file without channels");
    }
    _channels = info.channels;
    _rate = int(info.sample_rate);
    return Error::success();
}

uint64_t VorbisStream::frames() const {
    return _decoder ? stb_vorbis_stream_length_in_samples(_decoder) : 0;
}

size_t VorbisStream::read(int16_t *out, size_t frames) {
    if (!_decoder)
        return 0;
    size_t done = 0;
    // stb_vorbis counts in ints: a piece at a time.
    while (done < frames) {
        const size_t piece = std::min<size_t>(frames - done, 1u << 20);
        const int got = stb_vorbis_get_samples_short_interleaved(_decoder, _channels, out + done * size_t(_channels),
                                                                 int(piece * size_t(_channels)));
        if (got <= 0)
            break;
        done += size_t(got);
    }
    return done;
}

bool VorbisStream::rewind() {
    return _decoder && stb_vorbis_seek_start(_decoder) != 0;
}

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
