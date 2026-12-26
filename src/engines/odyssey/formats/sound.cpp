// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/sound.h"

#include "audio/decode.h"
#include "common/bytes.h"

#include <cstring>

namespace reluva::odyssey {

namespace {

// The empty header's size, and the MPEG frames' before a WAV, the same in
// every file that has them (sounds.md).
constexpr size_t kEmptyHeaderBytes = 58;
constexpr size_t kMP3BeforeBytes = 470;

bool riffWave(const std::vector<uint8_t> &b, size_t at) {
    return b.size() >= at + 12 && std::memcmp(b.data() + at, "RIFF", 4) == 0 &&
           std::memcmp(b.data() + at + 8, "WAVE", 4) == 0;
}

} // namespace

SoundWrapping soundWrapping(const std::vector<uint8_t> &bytes, size_t &start) {
    start = 0;
    // The empty header: a RIFF of 50 bytes, its own, and more after it.
    if (riffWave(bytes, 0) && readLE32(bytes.data() + 4) == kEmptyHeaderBytes - 8 && bytes.size() > kEmptyHeaderBytes) {
        start = kEmptyHeaderBytes;
        return SoundWrapping::kEmptyHeader;
    }
    // MPEG frames (a frame's sync, 11 bits set), then a WAV.
    if (bytes.size() >= 2 && bytes[0] == 0xff && (bytes[1] & 0xe0) == 0xe0 && riffWave(bytes, kMP3BeforeBytes)) {
        start = kMP3BeforeBytes;
        return SoundWrapping::kMP3Before;
    }
    return SoundWrapping::kPlain;
}

Error decodeGameSound(const std::vector<uint8_t> &bytes, audio::Sound &out) {
    size_t start = 0;
    soundWrapping(bytes, start);
    if (start == 0)
        return audio::decodeSound(bytes, out);
    return audio::decodeSound(std::vector<uint8_t>(bytes.begin() + std::ptrdiff_t(start), bytes.end()), out);
}

} // namespace reluva::odyssey
