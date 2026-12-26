// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/voc.h"

#include "audio/wav.h"
#include "common/bytes.h"

#include <algorithm>
#include <cstring>
#include <span>
#include <string>

namespace reluva::audio {

namespace {

constexpr char kMagic[] = "Creative Voice File\x1a";
constexpr size_t kMagicSize = sizeof(kMagic) - 1;
constexpr size_t kHeaderSize = 26;
// Written-out silence and repeats stop here: about 20 minutes at 44.1 kHz.
constexpr size_t kMaxSamples = size_t(100) << 20;
constexpr int kEndless = 0xffff;

enum Block : uint8_t {
    kEnd = 0,
    kSound = 1,
    kContinue = 2,
    kSilence = 3,
    kRepeat = 6,
    kRepeatEnd = 7,
    kExtended = 8,
    kNewSound = 9,
};

// The rate a Sound Blaster's time constant stands for.
int rateOf(uint8_t divisor) {
    return 1000000 / (256 - divisor);
}

// The format's number for a coding, as the WAV one; 0 for one not read.
void setCodec(WavFormat &f, int codec) {
    switch (codec) {
    case 0:
        f.tag = kWavePCM;
        f.bits = 8;
        break;
    case 4:
        f.tag = kWavePCM;
        f.bits = 16;
        break;
    case 6:
        f.tag = kWaveALaw;
        f.bits = 8;
        break;
    case 7:
        f.tag = kWaveMuLaw;
        f.bits = 8;
        break;
    default:
        f.tag = 0;
        break;
    }
}

} // namespace

bool isVoc(const std::vector<uint8_t> &data) {
    return data.size() >= kHeaderSize && std::memcmp(data.data(), kMagic, kMagicSize) == 0;
}

Error decodeVoc(const std::vector<uint8_t> &data, Sound &out) {
    out = Sound{};
    if (!isVoc(data))
        return Error::fail("not a Creative Voice file");
    WavFormat format;
    bool extended = false; // its rate and channels came in a block before the sound's
    size_t repeatFrom = 0;
    int repeats = 0;
    auto append = [&](std::span<const uint8_t> bytes) {
        if (!format.tag)
            return Error::fail("VOC file in a coding that isn't read");
        if (out.rate && (out.rate != format.rate || out.channels != format.channels))
            return Error::fail("VOC file whose rate or channels change");
        Sound part;
        if (Error err = decodeWavData(format, bytes, 0, part))
            return err;
        if (!out.rate) {
            out.rate = part.rate;
            out.channels = part.channels;
            out.format = part.format;
            out.sourceBits = part.sourceBits;
        }
        out.samples.insert(out.samples.end(), part.samples.begin(), part.samples.end());
        return Error::success();
    };
    for (size_t at = readLE16(data.data() + kMagicSize); at < data.size() && data[at] != kEnd;) {
        if (data.size() - at < 4)
            break;
        const uint8_t type = data[at];
        const size_t size = readLE16(data.data() + at + 1) | size_t(data[at + 3]) << 16;
        const auto body = std::span(data).subspan(at + 4, std::min(size, data.size() - at - 4));
        at += 4 + size;
        const auto needs = [&](size_t n) { return body.size() >= n; };
        switch (type) {
        case kSound:
            if (!needs(2))
                return Error::fail("VOC file with a block cut short");
            if (!extended) {
                format.rate = rateOf(body[0]);
                format.channels = 1;
                setCodec(format, body[1]);
            }
            extended = false;
            if (Error err = append(body.subspan(2)))
                return err;
            break;
        case kNewSound:
            if (!needs(12))
                return Error::fail("VOC file with a block cut short");
            format.rate = int(std::min(readLE32(body.data()), uint32_t(1000000)));
            format.channels = body[5];
            setCodec(format, readLE16(body.data() + 6));
            if (Error err = append(body.subspan(12)))
                return err;
            break;
        case kContinue:
            if (Error err = append(body))
                return err;
            break;
        case kExtended:
            if (!needs(4))
                return Error::fail("VOC file with a block cut short");
            // Stereo is played as one channel twice as fast.
            format.channels = body[3] ? 2 : 1;
            format.rate = int(256000000 / (65536 - uint32_t(readLE16(body.data()))) / uint32_t(format.channels));
            setCodec(format, body[2]);
            extended = true;
            break;
        case kSilence: {
            if (!needs(3))
                return Error::fail("VOC file with a block cut short");
            // At a rate of its own: as long at the sound's.
            const int rate = rateOf(body[2]);
            const uint64_t frames = uint64_t(readLE16(body.data())) + 1;
            if (!out.rate) {
                out.rate = rate;
                out.channels = 1;
                out.format = kWavePCM;
                out.sourceBits = 8;
            }
            const size_t more = size_t(frames * uint64_t(out.rate) / uint64_t(rate)) * size_t(out.channels);
            if (more > kMaxSamples - std::min(kMaxSamples, out.samples.size()))
                return Error::fail("VOC file that's too long");
            out.samples.resize(out.samples.size() + more, 0);
            break;
        }
        case kRepeat:
            if (!needs(2))
                return Error::fail("VOC file with a block cut short");
            repeats = readLE16(body.data());
            repeatFrom = out.samples.size();
            break;
        case kRepeatEnd: {
            const size_t length = out.samples.size() - repeatFrom;
            if (repeats == kEndless) {
                // What follows an endless repeat is never heard.
                if (length) {
                    out.loopStart = repeatFrom / size_t(out.channels);
                    out.loopEnd = out.frames();
                }
                return Error::success();
            }
            if (length * uint64_t(repeats) > kMaxSamples - std::min(kMaxSamples, out.samples.size()))
                return Error::fail("VOC file that's too long");
            out.samples.reserve(out.samples.size() + length * size_t(repeats));
            for (; repeats > 0; --repeats)
                for (size_t i = 0; i < length; ++i)
                    out.samples.push_back(out.samples[repeatFrom + i]);
            break;
        }
        default: // a marker, or text
            break;
        }
    }
    return out.samples.empty() ? Error::fail("VOC file without sound") : Error::success();
}

} // namespace reluva::audio
