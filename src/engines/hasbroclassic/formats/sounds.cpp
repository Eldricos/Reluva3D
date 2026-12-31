// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/formats/sounds.h"

#include "common/bytes.h"

#include <algorithm>
#include <span>

namespace reluva::hasbroclassic {

namespace {

constexpr size_t kEntries = 2048;
constexpr size_t kEntrySize = 204;
constexpr size_t kCountOffset = kEntries * kEntrySize;
constexpr size_t kSoundsOffset = kCountOffset + 8;
constexpr size_t kNameOffset = 8;
constexpr size_t kNameSize = 128;
constexpr size_t kFormatOffset = 0x98;
constexpr size_t kFormatSize = 50;
constexpr uint32_t kSeparate = 0xffffffff; // as a size

} // namespace

Error SoundBank::open(std::vector<uint8_t> data) {
    _data.clear();
    _sounds.clear();
    if (data.size() < kSoundsOffset)
        return Error::fail("the sounds' file is too short for its entries");
    const size_t count = readLE32(data.data() + kCountOffset);
    if (count > kEntries)
        return Error::fail("the sounds' file says it has more sounds than it can");
    std::vector<SoundEntry> sounds;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *p = data.data() + i * kEntrySize;
        SoundEntry entry;
        const uint8_t *name = p + kNameOffset;
        entry.name.assign(name, std::find(name, name + kNameSize, uint8_t(0)));
        entry.separate = readLE32(p) == kSeparate;
        if (!entry.separate) {
            entry.size = readLE32(p);
            entry.offset = readLE32(p + 4);
            if (entry.offset > data.size() || entry.size > data.size() - entry.offset)
                return Error::fail(entry.name + " isn't within the sounds' file");
        }
        if (Error e = audio::readWavFormat({p + kFormatOffset, kFormatSize}, entry.format))
            return Error::fail(entry.name + ": " + e.message);
        sounds.push_back(std::move(entry));
    }
    _data = std::move(data);
    _sounds = std::move(sounds);
    return Error::success();
}

Error SoundBank::decode(size_t index, audio::Sound &out) const {
    out = {};
    if (index >= _sounds.size())
        return Error::fail("there's no sound " + std::to_string(index));
    const SoundEntry &entry = _sounds[index];
    if (entry.separate)
        return Error::fail(entry.name + " is in a file of its own");
    return audio::decodeWavData(entry.format, std::span(_data).subspan(entry.offset, entry.size), 0, out);
}

} // namespace reluva::hasbroclassic
