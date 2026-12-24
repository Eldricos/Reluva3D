// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/texts.h"

#include "common/text.h"

#include <algorithm>

namespace reluva::zero {

namespace {

constexpr size_t kGlyphSize = 24;

} // namespace

Error readLocalization(const UcfbChunk &chunk, Localization &out) {
    out = {};
    UcfbChunk name;
    UcfbChunk body;
    if (!findChunk(chunk, tag("NAME"), name) || !findChunk(chunk, tag("BODY"), body))
        return Error::fail("texts without a language");
    out.language = name.text();
    // Each: its key, its whole size, then UTF-16 to a 0 and padding. A key
    // of size 0 ends them.
    for (size_t at = 0; at + 6 <= body.size;) {
        const size_t size = readLE16(body.data + at + 4);
        if (size == 0)
            return Error::success();
        if (size < 6 || size > body.size - at)
            break;
        std::vector<uint16_t> units;
        for (size_t i = 6; i + 2 <= size; i += 2) {
            const uint16_t unit = readLE16(body.data + at + i);
            if (unit == 0)
                break;
            units.push_back(unit);
        }
        out.texts.emplace_back(body.u32(at), text::utf16leToUtf8(units.data(), units.size()));
        at += size;
    }
    return Error::fail(out.language + ": its texts are cut short");
}

Error readFont(const UcfbChunk &chunk, Font &out) {
    out = {};
    UcfbChunk name;
    UcfbChunk head;
    UcfbChunk pages;
    UcfbChunk body;
    if (!findChunk(chunk, tag("NAME"), name) || !findChunk(chunk, tag("HEAD"), head) ||
        !findChunk(chunk, tag("FTEX"), pages) || !findChunk(chunk, tag("FBOD"), body) || head.size < 4)
        return Error::fail("a font that isn't all there");
    out.name = name.text();
    const size_t count = readLE16(head.data);
    out.lineHeight = head.data[3];
    if (body.size < count * kGlyphSize)
        return Error::fail(out.name + ": it hasn't all its characters");
    UcfbReader reader(pages);
    UcfbChunk c;
    while (reader.find(tag("tex_"), c)) {
        Texture page;
        if (Error err = readTexture(c, page))
            return err;
        out.pages.push_back(std::move(page));
    }
    for (size_t i = 0; i < count; ++i) {
        const size_t at = i * kGlyphSize;
        const uint8_t *p = body.data + at;
        Glyph g{readLE16(p), p[2], p[3], p[4], p[5], p[6], p[7]};
        g.u0 = body.f32(at + 8);
        g.u1 = body.f32(at + 12);
        g.v0 = body.f32(at + 16);
        g.v1 = body.f32(at + 20);
        if (g.page >= out.pages.size())
            return Error::fail(out.name + ": a character in no picture");
        out.glyphs.push_back(g);
    }
    return Error::success();
}

const Glyph *Font::find(uint32_t code) const {
    const auto it = std::find_if(glyphs.begin(), glyphs.end(), [&](const Glyph &g) { return g.code == code; });
    return it == glyphs.end() ? nullptr : &*it;
}

} // namespace reluva::zero
