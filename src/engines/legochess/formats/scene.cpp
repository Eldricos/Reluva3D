// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What makes up a scene: docs/engines/legochess/formats/loc.md and cut.md.

#include "engines/legochess/formats/scene.h"

#include "engines/legochess/formats/fields.h"

#include <cstdio>
#include <utility>

namespace reluva::legochess {

Error TextureList::parse(const std::vector<uint8_t> &data) {
    constexpr size_t kNameSize = 32;
    constexpr size_t kPageSize = 8;
    constexpr size_t kTileSize = 6;
    *this = {};
    Fields f(data);
    const uint32_t pageCount = f.u32(0);
    base = f.u32(4);
    const uint32_t tileCount = f.u32(8);
    name = f.text(12, kNameSize);
    const uint32_t pagesAt = f.u32(44);
    const uint32_t tilesAt = f.u32(48);
    if (f.failed())
        return Error::fail("too short for a .loc");
    if (!f.holds(pagesAt, pageCount, kPageSize) || !f.holds(tilesAt, tileCount, kTileSize))
        return Error::fail("the .loc's pages or pictures aren't in the file");
    for (size_t i = 0; i < pageCount; i++) {
        const uint32_t key = f.u32(pagesAt + i * kPageSize);
        Page page;
        // Its top byte says there's a colour (0x454c17).
        if (key >> 24)
            page.key = {uint8_t(key >> 16), uint8_t(key >> 8), uint8_t(key)};
        page.alphaPicture = f.u32(pagesAt + i * kPageSize + 4);
        pages.push_back(page);
    }
    for (size_t i = 0; i < tileCount; i++) {
        const size_t at = tilesAt + i * kTileSize;
        tiles.push_back(
            {f.u16(at), f.u8(at + 2), f.u8(at + 3), uint16_t(f.u8(at + 4) + 1), uint16_t(f.u8(at + 5) + 1)});
        if (tiles.back().page >= pageCount)
            return Error::fail("a picture of the .loc is on a page that isn't there");
    }
    return {};
}

std::string TextureList::pictureName(uint32_t number) const {
    char digits[16];
    std::snprintf(digits, sizeof digits, "%04u.BMP", unsigned(number));
    return name + digits;
}

Error CameraPath::parse(const std::vector<uint8_t> &data) {
    constexpr size_t kFrameSize = 32;
    frames.clear();
    Fields f(data);
    const uint32_t count = f.u32(0);
    if (f.failed() || !f.holds(4, count, kFrameSize))
        return Error::fail("the .cam's frames aren't in the file");
    for (size_t i = 0; i < count; i++) {
        const size_t at = 4 + i * kFrameSize;
        frames.push_back({f.f32(at), int32_t(f.u32(at + 4)), f.vec3(at + 8), f.vec3(at + 20)});
    }
    return {};
}

Error SoundCues::parse(const std::vector<uint8_t> &data) {
    frames.clear();
    if (data.size() % 4 != 0)
        return Error::fail("the .sfx is cut short");
    for (size_t at = 0; at < data.size(); at += 4) {
        if (data[at + 1] > uint8_t(Action::kVolume))
            return Error::fail("the .sfx does something that isn't known");
        frames.push_back({data[at], Action(data[at + 1]), data[at + 2]});
    }
    return {};
}

const char *SoundNames::Sound::folder() const {
    // By the scene's loader (0x410d70).
    if (number >= 0x92)
        return "Ambient/";
    if (number >= 0x69)
        return "dw/";
    return number >= 0x14 ? "hb/" : "";
}

Error SoundNames::parse(const std::vector<uint8_t> &data) {
    constexpr size_t kNameSize = 35;
    constexpr size_t kSoundSize = 4 + kNameSize;
    sounds.clear();
    if (data.size() % kSoundSize != 0)
        return Error::fail("the .pal is cut short");
    Fields f(data);
    for (size_t at = 0; at < data.size(); at += kSoundSize)
        sounds.push_back({f.u32(at), f.text(at + 4, kNameSize)});
    return {};
}

const SoundNames::Sound *SoundNames::find(uint32_t number) const {
    for (const Sound &sound : sounds)
        if (sound.number == number)
            return &sound;
    return nullptr;
}

std::vector<std::string> parseObjectList(const std::vector<uint8_t> &data) {
    std::vector<std::string> out;
    std::string line;
    for (const uint8_t c : data) {
        if (c != '\r' && c != '\n') {
            line.push_back(char(c));
        } else if (!line.empty()) {
            out.push_back(std::exchange(line, {}));
        }
    }
    if (!line.empty())
        out.push_back(line);
    return out;
}

} // namespace reluva::legochess
