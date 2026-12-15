// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MSACM32's conversion streams, as Microsoft documents acmStreamOpen and
// the rest: Microsoft's GSM 6.10 (WAVE_FORMAT_GSM610, mono) to 16-bit PCM
// at its rate, on Reluva's decoder (audio/gsm610.h), and PCM to the same
// PCM. Conversions are done when asked, whatever the flags say: a stream
// opened to be asynchronous is never waited on, and its callback isn't
// called.

#include "emulation/x86/win32.h"

#include "audio/gsm610.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>

namespace reluva::x86 {

namespace {

using audio::Gsm610Decoder;

constexpr uint32_t kOk = 0;
constexpr uint32_t kInvalidHandle = 5;        // MMSYSERR_INVALHANDLE
constexpr uint32_t kInvalidParam = 11;        // MMSYSERR_INVALPARAM
constexpr uint32_t kNotPossible = 512;        // ACMERR_NOTPOSSIBLE
constexpr uint32_t kUnprepared = 514;         // ACMERR_UNPREPARED
constexpr uint32_t kOpenQuery = 0x1;          // ACM_STREAMOPENF_QUERY
constexpr uint32_t kConvertStart = 0x10;      // ACM_STREAMCONVERTF_START
constexpr uint32_t kSizeDestination = 0x1;    // ACM_STREAMSIZEF_DESTINATION
constexpr uint32_t kStatusDone = 0x10000;     // ACMSTREAMHEADER_STATUSF_DONE
constexpr uint32_t kStatusPrepared = 0x20000; // ACMSTREAMHEADER_STATUSF_PREPARED
constexpr uint32_t kHeaderSize = 84;          // ACMSTREAMHEADER
constexpr uint16_t kPcm = 1;
constexpr uint16_t kGsm610 = 0x31;

// A WAVEFORMATEX's fields.
struct WaveFormat {
    uint16_t tag = 0;
    uint16_t channels = 0;
    uint32_t rate = 0;
    uint16_t blockAlign = 0;
    uint16_t bits = 0;
};

WaveFormat readFormat(Cpu &c, uint32_t at) {
    WaveFormat f;
    if (!at || !c.valid(at, 16))
        return f;
    f.tag = c.read16(at);
    f.channels = c.read16(at + 2);
    f.rate = c.read32(at + 4);
    f.blockAlign = c.read16(at + 12);
    f.bits = c.read16(at + 14);
    return f;
}

struct Stream {
    bool gsm = false;      // else PCM copied as it is
    uint32_t blockIn = 0;  // bytes taken at a time
    uint32_t blockOut = 0; // bytes each makes
    Gsm610Decoder decoder;
};

// Whether a stream can convert `from` into `to`, and how.
bool plan(const WaveFormat &from, const WaveFormat &to, Stream &s) {
    if (from.tag == kGsm610 && from.channels == 1 && from.blockAlign == Gsm610Decoder::kMsBlockBytes &&
        to.tag == kPcm && to.bits == 16 && to.channels == 1 && to.rate == from.rate) {
        s.gsm = true;
        s.blockIn = Gsm610Decoder::kMsBlockBytes;
        s.blockOut = Gsm610Decoder::kMsBlockSamples * 2;
        return true;
    }
    if (from.tag == kPcm && to.tag == kPcm && from.channels == to.channels && from.rate == to.rate &&
        from.bits == to.bits && from.blockAlign) {
        s.blockIn = s.blockOut = from.blockAlign;
        return true;
    }
    return false;
}

} // namespace

void Win32Process::addAudioCodecStandIns() {
    const char *a = "MSACM32.dll";
    auto streams = std::make_shared<std::map<uint32_t, Stream>>();
    auto next = std::make_shared<uint32_t>(0x7d0000);
    // acmStreamOpen(HACMSTREAM *, driver, from, to, filter, callback,
    // value, flags): no filters.
    stdcall(a, "acmStreamOpen", 8, [streams, next](Cpu &c) {
        if (c.arg(0) && c.valid(c.arg(0), 4))
            c.write32(c.arg(0), 0);
        Stream s;
        if (c.arg(4) || !plan(readFormat(c, c.arg(2)), readFormat(c, c.arg(3)), s))
            return kNotPossible;
        if (c.arg(7) & kOpenQuery)
            return kOk;
        if (!c.arg(0) || !c.valid(c.arg(0), 4))
            return kInvalidParam;
        const uint32_t handle = (*next)++;
        (*streams)[handle] = s;
        c.write32(c.arg(0), handle);
        return kOk;
    });
    stdcall(a, "acmStreamClose", 2, [streams](Cpu &c) { return streams->erase(c.arg(0)) ? kOk : kInvalidHandle; });
    stdcall(a, "acmStreamReset", 2, [streams](Cpu &c) { return streams->contains(c.arg(0)) ? kOk : kInvalidHandle; });
    // acmStreamSize(stream, bytes, DWORD *out, flags): what so many bytes
    // of the source make, or (DESTINATION) what so many take.
    stdcall(a, "acmStreamSize", 4, [streams](Cpu &c) {
        const auto it = streams->find(c.arg(0));
        if (it == streams->end())
            return kInvalidHandle;
        if (!c.valid(c.arg(2), 4))
            return kInvalidParam;
        const Stream &s = it->second;
        const bool back = (c.arg(3) & kSizeDestination) != 0;
        const uint32_t blocks = c.arg(1) / (back ? s.blockOut : s.blockIn);
        c.write32(c.arg(2), blocks * (back ? s.blockIn : s.blockOut));
        return blocks ? kOk : kNotPossible;
    });
    // ACMSTREAMHEADER: its size, status, user value, then the source's
    // buffer, length and length used, and the destination's, at 12 on.
    const auto header = [streams](Cpu &c) -> uint32_t {
        if (!streams->contains(c.arg(0)))
            return 0;
        const uint32_t h = c.arg(1);
        return h && c.valid(h, kHeaderSize) && c.read32(h) >= kHeaderSize ? h : 0;
    };
    stdcall(a, "acmStreamPrepareHeader", 3, [header](Cpu &c) {
        const uint32_t h = header(c);
        if (!h)
            return kInvalidParam;
        c.write32(h + 4, (c.read32(h + 4) | kStatusPrepared) & ~kStatusDone);
        return kOk;
    });
    stdcall(a, "acmStreamUnprepareHeader", 3, [header](Cpu &c) {
        const uint32_t h = header(c);
        if (!h)
            return kInvalidParam;
        if (!(c.read32(h + 4) & kStatusPrepared))
            return kUnprepared;
        c.write32(h + 4, c.read32(h + 4) & ~kStatusPrepared);
        return kOk;
    });
    // acmStreamConvert(stream, header, flags): as many whole blocks as
    // the source has and the destination has room for.
    stdcall(a, "acmStreamConvert", 3, [streams, header](Cpu &c) {
        const uint32_t h = header(c);
        if (!h)
            return kInvalidParam;
        uint32_t status = c.read32(h + 4);
        if (!(status & kStatusPrepared))
            return kUnprepared;
        Stream &s = streams->at(c.arg(0));
        if (c.arg(2) & kConvertStart)
            s.decoder.reset();
        const uint32_t from = c.read32(h + 12);
        const uint32_t to = c.read32(h + 28);
        const uint32_t blocks = std::min(c.read32(h + 16) / s.blockIn, c.read32(h + 32) / s.blockOut);
        if (blocks && (!c.valid(from, blocks * s.blockIn) || !c.valid(to, blocks * s.blockOut)))
            return kInvalidParam;
        uint8_t *memory = c.memory().data();
        for (uint32_t i = 0; i < blocks; ++i) {
            if (s.gsm) {
                std::array<int16_t, Gsm610Decoder::kMsBlockSamples> pcm{};
                s.decoder.decodeMsBlock(memory + from + i * s.blockIn, pcm.data());
                std::memcpy(memory + to + i * s.blockOut, pcm.data(), s.blockOut);
            } else {
                std::memmove(memory + to + i * s.blockOut, memory + from + i * s.blockIn, s.blockIn);
            }
        }
        c.write32(h + 20, blocks * s.blockIn);
        c.write32(h + 36, blocks * s.blockOut);
        status |= kStatusDone;
        c.write32(h + 4, status);
        return kOk;
    });
}

} // namespace reluva::x86
