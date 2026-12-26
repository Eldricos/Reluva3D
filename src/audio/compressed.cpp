// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/compressed.h"

#include <array>
#include <cstring>
#include <limits>
#include <memory>
#include <numeric>

// The decoders' own code, here only: stb_vorbis is a single source file,
// dr_flac a header whose implementation one file includes.
// Without a file's comments, nothing takes the memory that their lengths ask
// for, which in a damaged file may be 2 GB.
#define STB_VORBIS_NO_COMMENTS
#include "stb_vorbis.c"
#define DR_FLAC_IMPLEMENTATION
#include "dr_flac.h"

namespace reluva::audio {

namespace {

// 1 GB of them, or 100 minutes of a CD, where the caller sets no limit: a small file made for it could ask for any
// number.
constexpr size_t kMostSamples = size_t(1) << 29;

constexpr size_t kLongestBlock = 8192; // Ogg Vorbis's own limit, in samples a channel

// How much of an Ogg file, from the start of a page, is one stream: up to
// the first page of another, in files joined end to end.
size_t streamSize(const uint8_t *data, size_t size) {
    constexpr size_t kHeader = 27; // then a page's lacing values, how many the last byte of it
    constexpr uint8_t kFirstPage = 2;
    size_t at = 0;
    while (size - at >= kHeader && std::memcmp(data + at, "OggS", 4) == 0) {
        if (at > 0 && (data[at + 5] & kFirstPage))
            return at;
        const size_t segments = data[at + 26];
        if (size - at < kHeader + segments)
            break;
        const uint8_t *lacing = data + at + kHeader;
        const size_t page = std::accumulate(lacing, lacing + segments, kHeader + segments);
        if (size - at < page)
            break;
        at += page;
    }
    return size;
}

// Adds a stream's sound to `out`, if it goes on with the same channels and rate. (Not by
// stb_vorbis_decode_memory: it takes a frame without samples, which a cut file has near its start, for the end.)
// It stops once there are more than `mostFrames`.
bool decodeStream(const uint8_t *data, size_t size, Sound &out, size_t mostFrames) {
    int error = 0;
    const std::unique_ptr<stb_vorbis, decltype(&stb_vorbis_close)> file(
        stb_vorbis_open_memory(data, int(size), &error, nullptr), &stb_vorbis_close);
    if (!file)
        return false;
    const stb_vorbis_info info = stb_vorbis_get_info(file.get());
    if (info.channels <= 0 || info.sample_rate == 0 || info.sample_rate > unsigned(std::numeric_limits<int>::max()))
        return false;
    if (!out.samples.empty() && (out.channels != info.channels || out.rate != int(info.sample_rate)))
        return false;
    out.channels = info.channels;
    out.rate = int(info.sample_rate);
    std::vector<short> frame(kLongestBlock * size_t(info.channels));
    while (out.samples.size() < kMostSamples && out.frames() <= mostFrames) {
        const int frames =
            stb_vorbis_get_frame_short_interleaved(file.get(), info.channels, frame.data(), int(frame.size()));
        if (frames == 0 && (file->eof || stb_vorbis_get_error(file.get()) != VORBIS__no_error))
            break;
        out.samples.insert(out.samples.end(), frame.begin(), frame.begin() + ptrdiff_t(frames) * info.channels);
    }
    return true;
}

} // namespace

Error decodeVorbis(const std::vector<uint8_t> &data, Sound &out, size_t mostFrames) {
    out = Sound{};
    out.format = kFormatVorbis;
    if (data.size() > size_t(std::numeric_limits<int>::max()))
        return Error::fail("too large an Ogg Vorbis file");
    for (size_t at = 0; at < data.size();) {
        const size_t size = streamSize(data.data() + at, data.size() - at);
        if (!decodeStream(data.data() + at, size, out, mostFrames))
            break;
        if (out.frames() > mostFrames)
            return Error::fail(kTooLong);
        at += size;
    }
    if (out.samples.empty())
        return Error::fail("not an Ogg Vorbis file, or a broken one");
    out.samples.shrink_to_fit(); // it grew by doubling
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
