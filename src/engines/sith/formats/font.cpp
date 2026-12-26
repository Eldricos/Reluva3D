// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sith/formats/font.h"

#include "common/bytes.h"

#include <cstring>
#include <iterator>
#include <string>

namespace reluva::sith {

namespace {

constexpr uint32_t kVersion = 10;
constexpr size_t kHeaderSize = 40;

} // namespace

Error parseFont(const std::vector<uint8_t> &data, Font &out) {
    out = Font{};
    if (data.size() < kHeaderSize || std::memcmp(data.data(), "SFNT", 4) != 0)
        return Error::fail("not a font: no SFNT header");
    if (readLE32(&data[4]) != kVersion)
        return Error::fail("font version " + std::to_string(readLE32(&data[4])) + ", not 10");
    out.gap = int32_t(readLE32(&data[8]));
    out.spaceWidth = int32_t(readLE32(&data[12]));
    out.fallback = uint16_t(readLE32(&data[16]));
    const uint32_t ranges = readLE32(&data[20]);

    size_t pos = kHeaderSize;
    for (uint32_t r = 0; r < ranges; ++r) {
        if (pos + 4 > data.size())
            return Error::fail("font cut short in range " + std::to_string(r));
        const uint16_t first = readLE16(&data[pos]);
        const uint16_t last = readLE16(&data[pos + 2]);
        pos += 4;
        if (last < first || pos + size_t(last - first + 1) * 8 > data.size())
            return Error::fail("font range " + std::to_string(r) + " runs past the end");
        for (uint32_t c = first; c <= last; ++c) {
            out.glyphs[uint16_t(c)] = {int32_t(readLE32(&data[pos])), int32_t(readLE32(&data[pos + 4]))};
            pos += 8;
        }
    }
    if (Error err = parseBitmap(data.data() + pos, data.size() - pos, out.strip))
        return Error::fail("font's glyphs: " + err.message);
    if (out.strip.cels.empty())
        return Error::fail("font's glyph picture has no cels");
    const int stripWidth = out.strip.cels[0].w;
    for (const auto &[code, g] : out.glyphs)
        if (g.x < 0 || g.width < 0 || g.x + g.width > stripWidth)
            return Error::fail("font's glyph " + std::to_string(code) + " is outside its picture");
    return Error::success();
}

std::vector<uint8_t> writeFont(const Font &font) {
    std::vector<uint8_t> out(kHeaderSize, 0);
    std::memcpy(out.data(), "SFNT", 4);
    writeLE32(&out[4], kVersion);
    writeLE32(&out[8], uint32_t(font.gap));
    writeLE32(&out[12], uint32_t(font.spaceWidth));
    writeLE32(&out[16], font.fallback);
    uint32_t ranges = 0;
    for (auto it = font.glyphs.begin(); it != font.glyphs.end();) {
        auto end = std::next(it);
        while (end != font.glyphs.end() && end->first == std::prev(end)->first + 1)
            ++end;
        const size_t at = out.size();
        out.resize(at + 4);
        writeLE16(&out[at], it->first);
        writeLE16(&out[at + 2], std::prev(end)->first);
        for (; it != end; ++it) {
            const size_t g = out.size();
            out.resize(g + 8);
            writeLE32(&out[g], uint32_t(it->second.x));
            writeLE32(&out[g + 4], uint32_t(it->second.width));
        }
        ++ranges;
    }
    writeLE32(&out[20], ranges);
    const std::vector<uint8_t> strip = writeBitmap(font.strip);
    out.insert(out.end(), strip.begin(), strip.end());
    return out;
}

} // namespace reluva::sith
