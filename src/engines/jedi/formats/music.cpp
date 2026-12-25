// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/music.h"

#include "common/bytes.h"

#include <algorithm>
#include <span>
#include <string_view>

namespace reluva::jedi {

namespace {

constexpr size_t kChunkHeaderSize = 8;

bool isChunk(std::span<const uint8_t> data, std::string_view type) {
    return data.size() >= kChunkHeaderSize &&
           std::ranges::equal(type, data.first(type.size()), [](char a, uint8_t b) { return uint8_t(a) == b; });
}

} // namespace

Error parseMusic(const std::vector<uint8_t> &data, audio::MidiTracks &out) {
    out = {};
    std::span<const uint8_t> left = data;
    if (!isChunk(left, "MIDI"))
        return Error::fail("not a piece of music");
    if (readBE32(&left[4]) > left.size() - kChunkHeaderSize)
        return Error::fail("it ends before its music does");
    left = left.subspan(kChunkHeaderSize, readBE32(&left[4]));
    if (isChunk(left, "MDpg")) {
        const size_t size = readBE32(&left[4]);
        if (size > left.size() - kChunkHeaderSize)
            return Error::fail("its list of programs runs past the end");
        left = left.subspan(kChunkHeaderSize + size);
    }
    return audio::readMidiTracks(left, out);
}

} // namespace reluva::jedi
