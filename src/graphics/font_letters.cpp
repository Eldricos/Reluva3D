// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/font_letters.h"

#include "graphics/bitmap_letters.h"
#include "graphics/made_letters.h"

#include <algorithm>
#include <map>
#include <mutex>
#include <optional>
#include <utility>

namespace reluva::font {

namespace {

// The font's own glyphs as a bitmap font's: 1 ink, 0 clear.
class OwnGlyphs {
public:
    const BitmapGlyph *glyph(uint32_t letter) const {
        auto it = _glyphs.find(letter);
        if (it == _glyphs.end()) {
            std::optional<BitmapGlyph> made;
            if (const auto own = fontGlyph(letter)) {
                made = BitmapGlyph{kGlyphColumns, kGlyphRows, std::vector<uint8_t>(kGlyphColumns * kGlyphRows)};
                for (int row = 0; row < kGlyphRows; ++row)
                    for (int col = 0; col < kGlyphColumns; ++col)
                        made->pixels[size_t(row * kGlyphColumns + col)] = ((*own)[size_t(row)] >> (4 - col)) & 1;
            }
            it = _glyphs.emplace(letter, std::move(made)).first;
        }
        return it->second ? &*it->second : nullptr;
    }

private:
    mutable std::map<uint32_t, std::optional<BitmapGlyph>> _glyphs;
};

// A bitmap font's glyph in the cell: its ink's columns, those of a wider
// one merged into the cell's, a narrower one's centred.
Glyph inCell(const BitmapGlyph &glyph, uint8_t clear) {
    int first = glyph.width;
    int last = -1;
    for (int row = 0; row < glyph.height; ++row)
        for (int col = 0; col < glyph.width; ++col)
            if (glyph.pixels[size_t(row * glyph.width + col)] != clear) {
                first = std::min(first, col);
                last = std::max(last, col);
            }
    Glyph out{};
    if (last < first)
        return out;
    const int ink = last - first + 1;
    const int shift = ink < kGlyphColumns ? (kGlyphColumns - ink) / 2 : 0;
    for (int row = 0; row < std::min(glyph.height, kGlyphRows); ++row)
        for (int col = first; col <= last; ++col) {
            if (glyph.pixels[size_t(row * glyph.width + col)] == clear)
                continue;
            const int to = ink <= kGlyphColumns ? col - first + shift : (col - first) * kGlyphColumns / ink;
            out[size_t(row)] |= uint8_t(0x10 >> to);
        }
    return out;
}

struct Letters {
    std::mutex lock;
    OwnGlyphs own;
    std::unique_ptr<BitmapLetters> built;
    std::shared_ptr<const MadeLetters> made;
    std::map<uint32_t, std::optional<Glyph>> kept;
};

} // namespace

ExtraLetters translationLetters(std::shared_ptr<ttf::Font> made) {
    auto letters = std::make_shared<Letters>();
    letters->built =
        std::make_unique<BitmapLetters>([own = &letters->own](uint32_t letter) { return own->glyph(letter); });
    if (made)
        if (const auto measure =
                measureBitmapFont([own = &letters->own](uint32_t letter) { return own->glyph(letter); }, 0))
            letters->made = std::make_shared<MadeLetters>(std::move(made), *measure);
    return [letters](uint32_t letter) -> std::optional<Glyph> {
        const std::lock_guard<std::mutex> guard(letters->lock);
        if (const auto it = letters->kept.find(letter); it != letters->kept.end())
            return it->second;
        std::optional<Glyph> out;
        if (fontGlyph(letter)) {
            // the font's own, drawn without these
        } else if (const BitmapGlyph *built = letters->built->glyph(letter)) {
            out = inCell(*built, 0);
        } else if (const BitmapGlyph *glyph = letters->made ? letters->made->glyph(letter) : nullptr) {
            out = inCell(*glyph, letters->made->measure().clear);
        }
        letters->kept.emplace(letter, out);
        return out;
    };
}

bool drawsLetter(uint32_t letter, const ExtraLetters &extra) {
    return fontGlyph(letter) || (extra && extra(letter));
}

} // namespace reluva::font
