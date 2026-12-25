// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/level.h"

#include "common/bytes.h"
#include "engines/keen/rlew.h"

namespace reluva::keen::vorticons {

namespace {

constexpr uint16_t kMark = 0xfefe;
constexpr size_t kHeaderWords = 16;
constexpr size_t kPlanes = 2;
constexpr size_t kLargest = 0x1'0000; // the game unpacks a level into 64 KB

} // namespace

Error readLevel(std::span<const uint8_t> file, Level &out) {
    out = {};
    if (file.size() < 4)
        return Error::fail("it's too short");
    const size_t size = readLE32(file.data());
    if (size > kLargest || size % 2 || size < kHeaderWords * 2)
        return Error::fail("it doesn't start as a level does");
    std::vector<uint16_t> words;
    size_t used = 0;
    if (Error err = unpackRlew(file.subspan(4), kMark, size / 2, words, used))
        return err;
    if (used + 4 != file.size())
        return Error::fail("it goes on after the level");
    const size_t cells = size_t(words[0]) * words[1];
    const size_t plane = words[7] / 2;
    if (words[2] != kPlanes || cells == 0 || cells > plane || words.size() < kHeaderWords + kPlanes * plane)
        return Error::fail("its size isn't what it says");
    out.width = words[0];
    out.height = words[1];
    const auto tiles = words.begin() + kHeaderWords;
    const auto objects = tiles + ptrdiff_t(plane);
    out.tiles.assign(tiles, tiles + ptrdiff_t(cells));
    out.objects.assign(objects, objects + ptrdiff_t(cells));
    return Error::success();
}

} // namespace reluva::keen::vorticons
