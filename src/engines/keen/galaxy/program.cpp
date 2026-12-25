// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/program.h"

#include "common/bytes.h"
#include "common/lzexe.h"
#include "engines/keen/dos_screen.h"

#include <array>
#include <utility>

namespace reluva::keen::galaxy {

namespace {

constexpr size_t kMaps = 100;
constexpr uint32_t kNoMap = 0xffffffff;

// Where everything is in a release's unpacked program.
struct Places {
    size_t programSize;
    size_t graphicsHead;
    size_t graphicsDictionary;
    size_t audioHead;
    size_t audioChunks;
    size_t audioDictionary;
    size_t mapHead; // the tiles' lists follow it
    size_t startScreen;
    size_t sounds;
    GraphicsLayout layout;
};

const std::array<Places, 2> &places() {
    using enum ExtraKind;
    static const std::array<Places, 2> kPlaces = {{
        {0x3d740,
         0x21080,
         0x358f6,
         0x20df0,
         162,
         0x354f6,
         0x24830,
         0x1fe40,
         52,
         {4751,
          521,
          523,
          1296,
          2916,
          {kDosScreen, kLetters, kLetters, kDosScreen, kText, kText, kText, kText, kText, kText, kText, kDemo, kDemo,
           kDemo, kDemo, kDemo},
          80}},
        {0x3e370,
         0x21fc0,
         0x362c4,
         0x21c80,
         206,
         0x35ec4,
         0x25990,
         0x20cd0,
         64,
         {4931,
          448,
          450,
          1512,
          2952,
          {kText, kText, kText, kText, kText, kText, kText, kDosScreen, kLetters, kLetters, kDosScreen, kStars, kDemo,
           kDemo, kDemo, kDemo, kDemo},
          28}},
    }};
    return kPlaces;
}

} // namespace

Error Program::load(std::span<const uint8_t> file, int episode) {
    constexpr int kFirst = 4;
    *this = {};
    DosProgram program;
    if (Error err = unpackLzexe(file, program))
        return err;
    if (episode < kFirst || episode >= kFirst + int(places().size()))
        return Error::fail("there's no such episode");
    const Places &at = places()[size_t(episode - kFirst)];
    if (program.image.size() != at.programSize)
        return Error::fail("it isn't from a release Reluva knows");
    _image = std::move(program.image);
    const std::span<const uint8_t> image = _image;
    _layout = at.layout;
    _sounds = at.sounds;

    for (size_t i = 0; i <= _layout.chunks; ++i) {
        const uint8_t *entry = &image[at.graphicsHead + i * 3];
        _graphicsOffsets.push_back(readLE16(entry) | uint32_t(entry[2]) << 16);
    }
    for (size_t i = 0; i <= at.audioChunks; ++i)
        _audioOffsets.push_back(readLE32(&image[at.audioHead + i * 4]));
    if (Error err = _graphicsDictionary.load(image.subspan(at.graphicsDictionary)))
        return err;
    if (Error err = _audioDictionary.load(image.subspan(at.audioDictionary)))
        return err;

    _mapMark = readLE16(&image[at.mapHead]);
    for (size_t i = 0; i < kMaps; ++i) {
        const uint32_t map = readLE32(&image[at.mapHead + 2 + i * 4]);
        _mapOffsets.push_back(map == kNoMap ? 0 : map);
    }

    // Two lists of a byte for each tile of the back layer, then seven for the front one's.
    const std::span<const uint8_t> lists = image.subspan(at.mapHead + 2 + kMaps * 4);
    const size_t back = _layout.tileCount;
    const size_t front = _layout.maskedCount;
    for (size_t i = 0; i < back; ++i)
        _backTiles.push_back({lists[i], int8_t(lists[back + i])});
    for (size_t i = 0; i < front; ++i) {
        const auto of = [&](size_t list) { return lists[2 * back + list * front + i]; };
        _frontTiles.push_back({of(0), of(1), of(2), of(3), int8_t(of(4)), of(5), of(6)});
    }
    _startScreen = readDosScreen(image.subspan(at.startScreen));
    return Error::success();
}

} // namespace reluva::keen::galaxy
