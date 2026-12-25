// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/formats/font.h"

#include "common/bytes.h"

#include <utility>

namespace reluva::carmen {

namespace {

constexpr size_t kHeaderSize = 10;
constexpr size_t kCharacterHeaderSize = 6;

} // namespace

Error readFont(std::span<const uint8_t> data, Font &out) {
    const auto fits = [&](size_t at, size_t count) { return at <= data.size() && count <= data.size() - at; };
    const auto u16 = [&](size_t at) { return readLE16(data.data() + at); };
    if (!fits(0, kHeaderSize) || data[1] < data[0])
        return Error::fail("There's no font where the game's should be");
    const size_t count = size_t(data[1] - data[0]) + 1;
    if (!fits(kHeaderSize, count * 2))
        return Error::fail("The font is cut short");

    Font font;
    font.first = data[0];
    font.ascent = u16(2);
    font.descent = u16(4);
    font.lineGap = u16(6);
    font.spacing = u16(8);
    for (size_t i = 0; i < count; ++i) {
        const size_t at = u16(kHeaderSize + i * 2);
        if (!fits(at, kCharacterHeaderSize))
            return Error::fail("The font is cut short");
        Font::Character c;
        c.height = u16(at);
        c.width = u16(at + 2);
        const size_t size = size_t(c.height) * c.rowBytes();
        // A row's bytes are given too, but for a space.
        if (c.height && u16(at + 4) != c.rowBytes())
            return Error::fail("The font's character " + std::to_string(data[0] + i) + " is damaged");
        if (!fits(at + kCharacterHeaderSize, size))
            return Error::fail("The font is cut short");
        const auto rows = data.subspan(at + kCharacterHeaderSize, size);
        c.rows.assign(rows.begin(), rows.end());
        font.characters.push_back(std::move(c));
    }
    out = std::move(font);
    return Error::success();
}

} // namespace reluva::carmen
