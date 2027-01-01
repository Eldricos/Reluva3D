// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/formats/field.h"

#include "engines/director/formats/chunk_reader.h"

#include <algorithm>

namespace reluva::director {

namespace {

// A style's face, as the Macintosh's text styles have it.
constexpr uint8_t kBold = 1;
constexpr uint8_t kItalic = 2;
constexpr uint8_t kUnderlined = 4;

constexpr size_t kFrameAt = 3; // in the member's own part: how the field keeps its size
constexpr size_t kBoxAt = 14;  // its top, left, bottom and right
constexpr uint8_t kKeepsSize = 3;

constexpr size_t kFontsHeader = 8;
constexpr size_t kFontsList = 28; // after the header: how many, and more

} // namespace

Error readField(std::span<const uint8_t> data, Field &out) {
    out = {};
    ChunkReader reader(data);
    const uint32_t headerSize = reader.u32();
    const uint32_t textSize = reader.u32();
    const uint32_t stylesSize = reader.u32();
    reader.seek(headerSize);
    out.text = reader.text(textSize);
    ChunkReader styles(reader.bytes(stylesSize));
    const int count = styles.u16();
    for (int i = 0; i < count && !styles.failed(); ++i) {
        TextStyle style;
        style.first = styles.u32();
        style.lineHeight = styles.u16();
        style.ascent = styles.u16();
        style.font = styles.u16();
        const uint8_t face = styles.byte();
        style.bold = face & kBold;
        style.italic = face & kItalic;
        style.underlined = face & kUnderlined;
        styles.skip(1);
        style.size = styles.u16();
        style.color.r = uint8_t(styles.u16() >> 8);
        style.color.g = uint8_t(styles.u16() >> 8);
        style.color.b = uint8_t(styles.u16() >> 8);
        out.styles.push_back(style);
    }
    return reader.failed() || styles.failed() ? Error::fail("is damaged") : Error::success();
}

Error readFieldHeight(std::span<const uint8_t> details, int &out) {
    ChunkReader reader(details);
    reader.seek(kFrameAt);
    const bool keepsSize = reader.byte() == kKeepsSize;
    reader.seek(kBoxAt);
    const int top = reader.s16();
    reader.skip(2); // its left
    const int bottom = reader.s16();
    out = keepsSize && !reader.failed() ? std::max(bottom - top, 0) : 0;
    return reader.failed() ? Error::fail("is damaged") : Error::success();
}

Error readFonts(std::span<const uint8_t> data, std::map<int, std::string> &out) {
    out.clear();
    ChunkReader reader(data);
    const uint32_t listSize = reader.u32();
    const uint32_t namesSize = reader.u32();
    reader.seek(16);
    const uint32_t count = reader.u32();
    reader.seek(kFontsHeader + kFontsList);
    for (uint32_t i = 0; i < count && !reader.failed(); ++i) {
        ChunkReader names(data);
        names.seek(size_t(listSize) + kFontsHeader);
        names.skip(reader.u32());
        reader.skip(2); // which system's it is
        const int number = reader.u16();
        const uint32_t length = names.u32();
        if (names.failed() || length > namesSize)
            return Error::fail("has a damaged list of fonts");
        out[number] = names.text(length);
        if (names.failed())
            return Error::fail("has a damaged list of fonts");
    }
    return reader.failed() ? Error::fail("has a damaged list of fonts") : Error::success();
}

} // namespace reluva::director
