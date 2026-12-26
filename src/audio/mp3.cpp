// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/mp3.h"

#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"

#include <algorithm>
#include <string>
#include <utility>

namespace reluva::audio {

namespace {

// Where the MP3 frames start, past an ID3v2 tag: "ID3", version (2 bytes),
// flags, then a 28-bit size in four 7-bit bytes, not counting the 10-byte
// header (or a footer, flag 0x10).
size_t framesStart(const std::vector<uint8_t> &data) {
    if (data.size() < 10 || data[0] != 'I' || data[1] != 'D' || data[2] != '3')
        return 0;
    const size_t size = size_t(data[6] & 0x7f) << 21 | size_t(data[7] & 0x7f) << 14 | size_t(data[8] & 0x7f) << 7 |
                        size_t(data[9] & 0x7f);
    return 10 + size + ((data[5] & 0x10) ? 10 : 0);
}

// Decodes the next frame that has samples, from `at` (moved past it) into
// `pcm`. Returns its samples a channel, 0 if there are no more.
int nextFrame(mp3dec_t &dec, const std::vector<uint8_t> &data, size_t &at, mp3d_sample_t *pcm,
              mp3dec_frame_info_t &info) {
    while (at < data.size()) {
        const int samples = mp3dec_decode_frame(&dec, data.data() + at, int(data.size() - at), pcm, &info);
        if (info.frame_bytes == 0)
            break;
        at += size_t(info.frame_bytes);
        if (samples) // else skipped data, or a frame decoding needs more of
            return samples;
    }
    return 0;
}

} // namespace

Error decodeMp3(const std::vector<uint8_t> &data, Sound &out, size_t mostFrames) {
    out = Sound{};
    out.format = kFormatMp3;
    size_t at = framesStart(data);
    if (at > data.size())
        return Error::fail("ID3 tag runs past the end of the file");
    mp3dec_t dec;
    mp3dec_init(&dec);
    mp3d_sample_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
    mp3dec_frame_info_t info{};
    while (const int samples = nextFrame(dec, data, at, pcm, info)) {
        if (out.channels == 0) {
            out.channels = info.channels;
            out.rate = info.hz;
        } else if (info.channels != out.channels || info.hz != out.rate) {
            return Error::fail("the MP3 changes from " + std::to_string(out.rate) + " Hz, " +
                               std::to_string(out.channels) + " channel(s) to " + std::to_string(info.hz) + " Hz, " +
                               std::to_string(info.channels));
        }
        if (out.frames() + size_t(samples) > mostFrames)
            return Error::fail(kTooLong);
        out.samples.insert(out.samples.end(), pcm, pcm + size_t(samples) * size_t(info.channels));
    }
    if (out.channels == 0)
        return Error::fail("no MP3 frames found");
    return Error::success();
}

struct Mp3Stream::Decoder {
    std::shared_ptr<const std::vector<uint8_t>> data;
    bool loop = false;
    size_t start = 0; // of the frames
    size_t at = 0;
    int channels = 0;
    int rate = 0;
    mp3dec_t dec{};
    mp3d_sample_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME] = {};
    // the frame decoded: its samples, all channels', and how many are read
    int have = 0;
    int used = 0;
    bool done = false;

    void rewind() {
        mp3dec_init(&dec);
        at = start;
    }
    // The next frame into `pcm`, the first again after the last if it loops.
    void decode() {
        mp3dec_frame_info_t info{};
        int samples = nextFrame(dec, *data, at, pcm, info);
        if (!samples && loop) {
            rewind();
            samples = nextFrame(dec, *data, at, pcm, info);
        }
        if (channels == 0) {
            channels = info.channels;
            rate = info.hz;
        }
        done = !samples || info.channels != channels || info.hz != rate;
        have = done ? 0 : samples * channels;
        used = 0;
    }
    // To `wanted` samples (a channel) from the beginning: found by the
    // frames' headers, then decoded from a little before, as a frame's
    // sound also needs data and state left by those ahead of it.
    void seek(int64_t wanted) {
        constexpr size_t kBefore = 20;                  // more frames than the 511 bytes they may reach back
        std::vector<std::pair<size_t, int64_t>> frames; // where each is, and the samples before it
        int64_t samples = 0;
        mp3dec_frame_info_t info{};
        rewind();
        while (at < data->size() && samples <= wanted) {
            const int n = mp3dec_decode_frame(&dec, data->data() + at, int(data->size() - at), nullptr, &info);
            if (info.frame_bytes == 0)
                break;
            if (n)
                frames.emplace_back(at, samples);
            samples += n;
            at += size_t(info.frame_bytes);
        }
        rewind();
        if (samples <= wanted) {
            done = true;
            return;
        }
        const size_t target = frames.back().first;
        at = frames[frames.size() - std::min(frames.size(), kBefore + 1)].first;
        while (at < target) {
            mp3dec_decode_frame(&dec, data->data() + at, int(data->size() - at), pcm, &info);
            at += size_t(info.frame_bytes);
        }
        decode();
        used = std::min(have, int(wanted - frames.back().second) * channels);
    }
};

Mp3Stream::Mp3Stream(std::unique_ptr<Decoder> decoder) : _decoder(std::move(decoder)) {
}
Mp3Stream::~Mp3Stream() = default;

Error Mp3Stream::open(std::shared_ptr<const std::vector<uint8_t>> data, bool loop, double startSeconds,
                      std::shared_ptr<Mp3Stream> &out) {
    auto d = std::make_unique<Decoder>();
    d->data = std::move(data);
    d->start = framesStart(*d->data);
    d->rewind();
    d->decode();
    if (d->done)
        return Error::fail("no MP3 frames found");
    if (const auto wanted = int64_t(std::min(std::max(0.0, startSeconds), 1e6) * d->rate); wanted > 0)
        d->seek(wanted);
    if (d->done && loop) {
        d->rewind();
        d->decode();
    }
    d->loop = loop;
    out.reset(new Mp3Stream(std::move(d)));
    return Error::success();
}

int Mp3Stream::read(int16_t *out, int samples) {
    Decoder &d = *_decoder;
    int written = 0;
    while (written < samples && !d.done) {
        const int n = std::min(samples - written, d.have - d.used);
        std::copy(d.pcm + d.used, d.pcm + d.used + n, out + written);
        written += n;
        d.used += n;
        if (d.used == d.have)
            d.decode();
    }
    return written;
}

bool Mp3Stream::stereo() const {
    return _decoder->channels == 2;
}
int Mp3Stream::rate() const {
    return _decoder->rate;
}
bool Mp3Stream::ended() const {
    return _decoder->done;
}

} // namespace reluva::audio
