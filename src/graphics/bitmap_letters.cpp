// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/bitmap_letters.h"

#include "common/letters.h"

#include <algorithm>
#include <utility>

namespace reluva {

namespace {

using enum AccentPlace;

// The box of a glyph's drawn pixels, inclusive; empty if it has none.
struct Ink {
    int left = 0;
    int top = 0;
    int right = -1;
    int bottom = -1;
    bool empty() const { return right < left; }
    int width() const { return right - left + 1; }
    int height() const { return bottom - top + 1; }
};

uint8_t at(const BitmapGlyph &g, int x, int y) {
    return g.pixels[size_t(y) * size_t(g.width) + size_t(x)];
}

Ink inkOf(const BitmapGlyph &g, uint8_t clear, int fromRow = 0, int toRow = -1) {
    if (toRow < 0)
        toRow = g.height;
    Ink ink{g.width, g.height, -1, -1};
    for (int y = std::max(0, fromRow); y < std::min(toRow, g.height); y++)
        for (int x = 0; x < g.width; x++)
            if (at(g, x, y) != clear) {
                ink.left = std::min(ink.left, x);
                ink.right = std::max(ink.right, x);
                ink.top = std::min(ink.top, y);
                ink.bottom = std::max(ink.bottom, y);
            }
    if (ink.right < 0)
        return {};
    return ink;
}

BitmapGlyph cut(const BitmapGlyph &g, const Ink &ink) {
    BitmapGlyph out{ink.width(), ink.height(), {}};
    out.pixels.reserve(size_t(out.width) * size_t(out.height));
    for (int y = ink.top; y <= ink.bottom; y++)
        for (int x = ink.left; x <= ink.right; x++)
            out.pixels.push_back(at(g, x, y));
    return out;
}

BitmapGlyph turnedOver(const BitmapGlyph &g) {
    BitmapGlyph out = g;
    for (int y = 0; y < g.height; y++)
        for (int x = 0; x < g.width; x++)
            out.pixels[size_t(y) * size_t(g.width) + size_t(x)] = at(g, x, g.height - 1 - y);
    return out;
}

BitmapGlyph turnedRound(const BitmapGlyph &g) {
    BitmapGlyph out = g;
    for (int y = 0; y < g.height; y++)
        for (int x = 0; x < g.width; x++)
            out.pixels[size_t(y) * size_t(g.width) + size_t(x)] = at(g, g.width - 1 - x, y);
    return out;
}

// Two side by side, a clear column between.
BitmapGlyph doubled(const BitmapGlyph &g, uint8_t clear) {
    BitmapGlyph out{g.width * 2 + 1, g.height, {}};
    out.pixels.assign(size_t(out.width) * size_t(out.height), clear);
    for (int y = 0; y < g.height; y++)
        for (int x = 0; x < g.width; x++) {
            out.pixels[size_t(y) * size_t(out.width) + size_t(x)] = at(g, x, y);
            out.pixels[size_t(y) * size_t(out.width) + size_t(x + g.width + 1)] = at(g, x, y);
        }
    return out;
}

void draw(BitmapGlyph &onto, const BitmapGlyph &mark, int left, int top, uint8_t clear, int fromColumn = 0,
          int toColumn = -1) {
    if (toColumn < 0)
        toColumn = onto.width;
    for (int y = 0; y < mark.height; y++)
        for (int x = 0; x < mark.width; x++) {
            const int ox = left + x;
            const int oy = top + y;
            const uint8_t p = at(mark, x, y);
            if (p != clear && ox >= std::max(0, fromColumn) && ox < std::min(toColumn, onto.width) && oy >= 0 &&
                oy < onto.height)
                onto.pixels[size_t(oy) * size_t(onto.width) + size_t(ox)] = p;
        }
}

// Where a spacing accent may be had besides itself: the ASCII mark like it.
uint32_t asciiMark(uint32_t mark) {
    switch (mark) {
    case kAcuteAccent:
    case kApostropheAccent:
        return '\'';
    case kCircumflexAccent:
        return '^';
    case kTildeAccent:
        return '~';
    case kDiaeresisAccent:
        return '"';
    case kRingAccent:
        return 0x00b0; // the degree sign, in Latin-1
    case kCedillaAccent:
        return ',';
    case kMacronAccent:
        return '-';
    case kDotAccent:
        return '.';
    default:
        return 0;
    }
}

bool isCapital(uint32_t c) {
    return (c >= 'A' && c <= 'Z') || (c >= 0x0391 && c <= 0x03a9) || (c >= 0x0400 && c <= 0x042f);
}

// The letters an accent may be taken from: Latin-1's and Extended-A's,
// Greek's and Cyrillic's.
constexpr std::pair<uint32_t, uint32_t> kDonors[] = {{0x00c0, 0x0180}, {0x0386, 0x03d0}, {0x0400, 0x0460}};

bool below(AccentPlace place) {
    return place == kBelow || place == kOgonek;
}

} // namespace

BitmapLetters::BitmapLetters(Glyphs glyphs, uint8_t clear) : _glyphs(std::move(glyphs)), _clear(clear) {
}

const BitmapGlyph *BitmapLetters::own(uint32_t letter) const {
    const BitmapGlyph *g = _glyphs(letter);
    return g && g->width > 0 && g->height > 0 && g->pixels.size() == size_t(g->width) * size_t(g->height) ? g : nullptr;
}

bool BitmapLetters::builds(uint32_t letter) const {
    return !own(letter) && glyph(letter);
}

const BitmapGlyph *BitmapLetters::glyph(uint32_t letter) const {
    if (const BitmapGlyph *g = own(letter))
        return g;
    auto it = _built.find(letter);
    if (it == _built.end())
        it = _built.emplace(letter, build(letter)).first;
    return it->second ? &*it->second : nullptr;
}

std::optional<BitmapGlyph> BitmapLetters::base(uint32_t letter) const {
    if (const BitmapGlyph *g = own(letter))
        return *g;
    if (letter != kDotlessI)
        return std::nullopt;
    // An i less its dot: the ink above the first clear row under its top.
    const BitmapGlyph *i = own('i');
    if (!i)
        return std::nullopt;
    const Ink ink = inkOf(*i, _clear);
    if (ink.empty())
        return std::nullopt;
    for (int y = ink.top + 1; y < ink.bottom; y++)
        if (inkOf(*i, _clear, y, y + 1).empty() && !inkOf(*i, _clear, y + 1).empty()) {
            BitmapGlyph out = *i;
            std::fill(out.pixels.begin(), out.pixels.begin() + ptrdiff_t(y) * out.width, _clear);
            return out;
        }
    return std::nullopt;
}

std::optional<BitmapLetters::Accent> BitmapLetters::fromLetters(uint32_t mark, bool capital) const {
    // Those of a capital first for a capital, a small letter's for a small one:
    // a font may draw them flatter over a capital.
    std::optional<Accent> other;
    for (const auto &[first, end] : kDonors)
        for (uint32_t letter = first; letter < end; letter++) {
            const LetterParts *parts = letterParts(letter);
            if (!parts || parts->accent != mark || parts->place == kAfter || parts->place == kBefore)
                continue;
            const BitmapGlyph *donor = own(letter);
            const auto plain = donor ? base(parts->base) : std::nullopt;
            if (!plain || plain->height != donor->height)
                continue;
            const Ink letterInk = inkOf(*plain, _clear);
            if (letterInk.empty())
                continue;
            Ink ink = below(parts->place) ? inkOf(*donor, _clear, letterInk.bottom + 1)
                                          : inkOf(*donor, _clear, 0, letterInk.top);
            if (ink.empty())
                continue;
            const int gap = below(parts->place) ? ink.top - letterInk.bottom - 1 : letterInk.top - ink.bottom - 1;
            Accent found{cut(*donor, ink), gap};
            if (isCapital(parts->base) == capital)
                return found;
            if (!other)
                other = std::move(found);
        }
    return other;
}

std::optional<BitmapLetters::Accent> BitmapLetters::accent(uint32_t mark, bool capital, int depth) const {
    if (auto found = fromLetters(mark, capital))
        return found;
    const bool under = mark == kCedillaAccent || mark == kOgonekAccent;
    for (const uint32_t c : {mark, asciiMark(mark)}) {
        const BitmapGlyph *g = c ? own(c) : nullptr;
        const Ink ink = g ? inkOf(*g, _clear) : Ink{};
        if (!ink.empty())
            return Accent{cut(*g, ink), under ? 0 : 1};
    }
    if (depth > 0)
        return std::nullopt;
    std::optional<Accent> made;
    switch (mark) {
    case kCaronAccent:
        if ((made = accent(kCircumflexAccent, capital, depth + 1)))
            made->ink = turnedOver(made->ink);
        break;
    case kDoubleAcuteAccent:
        if ((made = accent(kAcuteAccent, capital, depth + 1)))
            made->ink = doubled(made->ink, _clear);
        break;
    case kOgonekAccent:
        if ((made = accent(kCedillaAccent, capital, depth + 1)))
            made->ink = turnedRound(made->ink);
        break;
    case kTonosAccent:
        // Greek's tonos is drawn as an acute, nearly upright, in most fonts.
        made = accent(kAcuteAccent, capital, depth + 1);
        break;
    default:
        break;
    }
    return made;
}

std::optional<BitmapGlyph> BitmapLetters::build(uint32_t letter) const {
    // Croatian's Đ is Icelandic's Ð, a D with a bar, in shape: Windows-1252's fonts have it.
    if (letter == 0x0110)
        if (const BitmapGlyph *eth = own(0x00d0))
            return *eth;
    const LetterParts *parts = letterParts(letter);
    if (!parts)
        return std::nullopt;
    auto out = base(parts->base);
    const auto mark = out ? accent(parts->accent, isCapital(parts->base)) : std::nullopt;
    const Ink ink = out ? inkOf(*out, _clear) : Ink{};
    if (!mark || ink.empty())
        return std::nullopt;
    const BitmapGlyph &m = mark->ink;
    const int centred = ink.left + (ink.width() - m.width) / 2;
    switch (parts->place) {
    case kAbove:
    case kBar: {
        const int top = std::max(0, ink.top - mark->gap - m.height);
        if (parts->place == kBar)
            draw(*out, m, centred, top, _clear, ink.left, ink.right + 1);
        else
            draw(*out, m, centred, top, _clear);
        break;
    }
    case kBelow:
    case kOgonek: {
        const int top = std::max(0, std::min(ink.bottom + 1 + mark->gap, out->height - m.height));
        draw(*out, m, parts->place == kOgonek ? ink.right - m.width + 1 : centred, top, _clear);
        break;
    }
    case kBefore: {
        // Wider by the tonos and a clear column, at the letter's top.
        BitmapGlyph wider{out->width + m.width + 1, out->height, {}};
        wider.pixels.assign(size_t(wider.width) * size_t(wider.height), _clear);
        draw(wider, *out, m.width + 1, 0, _clear);
        draw(wider, m, ink.left, ink.top, _clear);
        out = std::move(wider);
        break;
    }
    case kAfter: {
        // Wider by the apostrophe and a clear column, the space after it kept.
        const int left = ink.right + 2;
        BitmapGlyph wider{out->width + m.width + 1, out->height, {}};
        wider.pixels.assign(size_t(wider.width) * size_t(wider.height), _clear);
        draw(wider, *out, 0, 0, _clear);
        draw(wider, m, left, ink.top, _clear);
        out = std::move(wider);
        break;
    }
    }
    return out;
}

BitmapLetters::Glyphs glyphsInCodePage(std::function<const BitmapGlyph *(uint8_t)> byByte, text::CodePage codePage) {
    return [byByte = std::move(byByte), codePage](uint32_t letter) -> const BitmapGlyph * {
        return text::codePageHas(codePage, letter) ? byByte(text::codePageByte(codePage, letter)) : nullptr;
    };
}

std::function<bool(uint32_t)> bitmapFontLetters(std::shared_ptr<const BitmapLetters> letters,
                                                text::CodePage textCodePage, text::CodePage fontCodePage) {
    return [letters = std::move(letters), textCodePage, fontCodePage](uint32_t c) {
        return text::codePageShows(textCodePage, fontCodePage, c) && letters->has(c);
    };
}

} // namespace reluva
