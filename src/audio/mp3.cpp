// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/mp3.h"

#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"

#include <algorithm>
#include <cstring>
#include <string>

namespace reluva::audio {

Error decodeMp3(const std::vector<uint8_t> &data, Sound &out) {
    out = Sound{};
    out.format = kFormatMp3;
    size_t at = 0;
    // ID3v2: "ID3", version (2 bytes), flags, then a 28-bit size in four
    // 7-bit bytes, not counting the 10-byte header (or a footer, flag 0x10).
    if (data.size() >= 10 && data[0] == 'I' && data[1] == 'D' && data[2] == '3') {
        const size_t size = size_t(data[6] & 0x7f) << 21 | size_t(data[7] & 0x7f) << 14 | size_t(data[8] & 0x7f) << 7 |
                            size_t(data[9] & 0x7f);
        at = 10 + size + ((data[5] & 0x10) ? 10 : 0);
        if (at > data.size())
            return Error::fail("ID3 tag runs past the end of the file");
    }
    mp3dec_t dec;
    mp3dec_init(&dec);
    mp3d_sample_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
    while (at < data.size()) {
        mp3dec_frame_info_t info{};
        const int samples = mp3dec_decode_frame(&dec, data.data() + at, int(data.size() - at), pcm, &info);
        if (info.frame_bytes == 0)
            break; // no more frames
        at += size_t(info.frame_bytes);
        if (samples == 0)
            continue; // skipped data, or a frame decoding needs more of
        if (out.channels == 0) {
            out.channels = info.channels;
            out.rate = info.hz;
        } else if (info.channels != out.channels || info.hz != out.rate) {
            return Error::fail("the MP3 changes from " + std::to_string(out.rate) + " Hz, " +
                               std::to_string(out.channels) + " channel(s) to " + std::to_string(info.hz) + " Hz, " +
                               std::to_string(info.channels));
        }
        out.samples.insert(out.samples.end(), pcm, pcm + size_t(samples) * size_t(info.channels));
    }
    if (out.channels == 0)
        return Error::fail("no MP3 frames found");
    return Error::success();
}

bool isMpegRate(int rate) {
    for (const int r : {48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000})
        if (rate == r)
            return true;
    return false;
}

int mpegFrameSamples(int rate) {
    return rate >= 32000 ? 1152 : 576;
}

struct Mp3Stream::Decoder {
    mp3dec_t state;
};

Mp3Stream::Mp3Stream() : _decoder(std::make_unique<Decoder>()) {
    reset();
}

Mp3Stream::~Mp3Stream() = default;

void Mp3Stream::reset() {
    mp3dec_init(&_decoder->state);
    _bytes.clear();
    _at = 0;
    _following = false;
    _rate = _channels = 0;
}

void Mp3Stream::feed(std::span<const uint8_t> data, std::vector<int16_t> &out) {
    _bytes.insert(_bytes.end(), data.begin(), data.end());
    decode(false, out);
}

void Mp3Stream::finish(std::vector<int16_t> &out) {
    decode(true, out);
    _bytes.clear();
    _at = 0;
}

// Each frame goes to minimp3 on its own, which decodes a buffer that is
// exactly one frame as it would that frame in the whole stream. A frame
// that follows the last one is taken once it's whole; a new start, as
// minimp3 takes one, only if the header after it agrees, or if it ends the
// stream exactly. (minimp3 given the whole checks the next header of a
// frame that follows too, so a last frame with something else after it,
// such as an ID3v1 tag, is decoded here and not by decodeMp3.)
void Mp3Stream::decode(bool end, std::vector<int16_t> &out) {
    mp3d_sample_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
    while (_bytes.size() - _at >= HDR_SIZE) {
        const uint8_t *at = _bytes.data() + _at;
        const size_t left = _bytes.size() - _at;
        const size_t size = hdr_valid(at) ? size_t(hdr_frame_bytes(at, 0) + hdr_padding(at)) : 0;
        if (!size || HDR_IS_FREE_FORMAT(at)) {
            ++_at;
            _following = false;
            continue;
        }
        if (size > left) {
            if (end)
                _at = _bytes.size();
            break;
        }
        const bool follows = _following && hdr_compare(_last, at);
        if (!follows && !(end && size == left)) {
            if (size + HDR_SIZE > left) {
                if (!end)
                    break; // the header after it is still to come
                ++_at;
                continue;
            }
            if (!hdr_compare(at, at + size)) {
                ++_at;
                _following = false;
                continue;
            }
        }
        mp3dec_frame_info_t info{};
        const int samples = mp3dec_decode_frame(&_decoder->state, at, int(size), pcm, &info);
        std::memcpy(_last, at, HDR_SIZE);
        _following = true;
        _at += size;
        if (samples <= 0)
            continue; // the bit reservoir doesn't reach back far enough yet
        if (!_channels) {
            _channels = info.channels;
            _rate = info.hz;
        }
        if (info.channels == _channels && info.hz == _rate)
            out.insert(out.end(), pcm, pcm + size_t(samples) * size_t(info.channels));
    }
    // What's been decoded is let go now and then, not each time.
    if (_at > 65536 || _at == _bytes.size()) {
        _bytes.erase(_bytes.begin(), _bytes.begin() + ptrdiff_t(_at));
        _at = 0;
    }
}

} // namespace reluva::audio
