// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/made_letters.h"

#include "common/archive.h"
#include "graphics/truetype.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>

namespace reluva {

namespace {

constexpr uint8_t kHalfCovered = 128;
constexpr uint8_t kQuarterCovered = 64;

// Whether a pixel of a letter's coverage is ink: half covered, or a thin
// stroke's middle: a quarter covered or more, with no half-covered pixel
// beside it (an edge of solid ink isn't a stroke), and more covered than
// the pixel on one side of it, across or down, and no less than the
// other's. A thin stem between two pixels covers neither by half, and
// would be lost.
bool inked(const ttf::Font::Coverage &c, int x, int y) {
    const auto at = [&](int cx, int cy) -> int {
        return cx < 0 || cy < 0 || cx >= c.width || cy >= c.height
                   ? 0
                   : c.coverage[size_t(cy) * size_t(c.width) + size_t(cx)];
    };
    const int v = at(x, y);
    if (v >= kHalfCovered)
        return true;
    if (v < kQuarterCovered)
        return false;
    if (at(x - 1, y) >= kHalfCovered || at(x + 1, y) >= kHalfCovered || at(x, y - 1) >= kHalfCovered ||
        at(x, y + 1) >= kHalfCovered)
        return false;
    return (v > at(x - 1, y) && v >= at(x + 1, y)) || (v > at(x, y - 1) && v >= at(x, y + 1));
}

// The commonest of the values counted; the first counted on a tie.
template<typename T>
T commonest(const std::vector<T> &values) {
    std::map<T, int> counts;
    for (const T &v : values)
        counts[v]++;
    T best = values.front();
    int most = 0;
    for (const T &v : values)
        if (counts[v] > most)
            best = v, most = counts[v];
    return best;
}

struct Ink {
    int left = 0;
    int top = 0;
    int right = -1;
    int bottom = -1;
    bool empty() const { return right < left; }
};

Ink inkOf(const BitmapGlyph &g, uint8_t clear) {
    Ink ink{g.width, g.height, -1, -1};
    for (int y = 0; y < g.height; y++)
        for (int x = 0; x < g.width; x++)
            if (g.pixels[size_t(y) * size_t(g.width) + size_t(x)] != clear) {
                ink.left = std::min(ink.left, x);
                ink.right = std::max(ink.right, x);
                ink.top = std::min(ink.top, y);
                ink.bottom = std::max(ink.bottom, y);
            }
    return ink.right < 0 ? Ink{} : ink;
}

// The rows and columns of a letter's ink (inked), in its coverage's own.
Ink inkOf(const ttf::Font::Coverage &c) {
    Ink ink{c.width, c.height, -1, -1};
    for (int y = 0; y < c.height; y++)
        for (int x = 0; x < c.width; x++)
            if (inked(c, x, y)) {
                ink.left = std::min(ink.left, x);
                ink.right = std::max(ink.right, x);
                ink.top = std::min(ink.top, y);
                ink.bottom = std::max(ink.bottom, y);
            }
    return ink.right < 0 ? Ink{} : ink;
}

std::string measured() {
    std::string out;
    for (char c = 'A'; c <= 'Z'; c++)
        out += c;
    for (char c = 'a'; c <= 'z'; c++)
        out += c;
    for (char c = '0'; c <= '9'; c++)
        out += c;
    return out;
}

} // namespace

std::optional<BitmapFontMeasure> measureBitmapFont(const BitmapLetters::Glyphs &glyphs, uint8_t clear) {
    const BitmapGlyph *h = glyphs('H');
    if (!h || h->width <= 0 || h->height <= 0 || h->pixels.size() != size_t(h->width) * size_t(h->height))
        return std::nullopt;
    const Ink hInk = inkOf(*h, clear);
    if (hInk.empty())
        return std::nullopt;
    BitmapFontMeasure out;
    out.height = h->height;
    out.baseline = hInk.bottom;
    out.capitals = hInk.bottom - hInk.top + 1;
    out.clear = clear;
    std::vector<int> lefts;
    std::vector<int> spacings;
    std::vector<std::vector<uint8_t>> rows(size_t(out.height));
    std::vector<std::vector<uint8_t>> edges(size_t(out.height));
    std::vector<std::vector<uint8_t>> insides(size_t(out.height));
    for (const char c : measured()) {
        const BitmapGlyph *g = glyphs(uint32_t(c));
        if (!g || g->height != out.height || g->pixels.size() != size_t(g->width) * size_t(g->height))
            continue;
        const Ink ink = inkOf(*g, clear);
        if (ink.empty())
            continue;
        lefts.push_back(ink.left);
        spacings.push_back(g->width - 1 - ink.right);
        const auto clearAt = [g, clear](int x, int y) {
            return x < 0 || y < 0 || x >= g->width || y >= g->height ||
                   g->pixels[size_t(y) * size_t(g->width) + size_t(x)] == clear;
        };
        for (int y = 0; y < g->height; y++)
            for (int x = 0; x < g->width; x++)
                if (const uint8_t v = g->pixels[size_t(y) * size_t(g->width) + size_t(x)]; v != clear) {
                    rows[size_t(y)].push_back(v);
                    const bool edge = clearAt(x - 1, y) || clearAt(x + 1, y) || clearAt(x, y - 1) || clearAt(x, y + 1);
                    (edge ? edges : insides)[size_t(y)].push_back(v);
                }
    }
    out.left = commonest(lefts);
    out.spacing = commonest(spacings);
    // A row with none takes the nearest that has, the one above on a tie;
    // with none in any row, a letter's edge or inside is its ink's.
    const auto byRow = [&out](const std::vector<std::vector<uint8_t>> &values, const std::vector<uint8_t> &none) {
        std::vector<uint8_t> result = none;
        for (int y = 0; y < out.height; y++)
            for (int d = 0; d < out.height; d++) {
                if (y - d >= 0 && !values[size_t(y - d)].empty()) {
                    result[size_t(y)] = commonest(values[size_t(y - d)]);
                    break;
                }
                if (y + d < out.height && !values[size_t(y + d)].empty()) {
                    result[size_t(y)] = commonest(values[size_t(y + d)]);
                    break;
                }
            }
        return result;
    };
    out.ink = byRow(rows, std::vector<uint8_t>(size_t(out.height), clear));
    out.edge = byRow(edges, out.ink);
    out.fill = byRow(insides, out.ink);
    // Grey levels around a solid letter look like an outline, but its
    // solid colour reaches the clear wherever a stroke ends on a pixel's
    // side; an outline's inside never does. Strokes a pixel wide, shaded,
    // have hardly any inside to outline (Elite Force's tiny font).
    size_t edgePixels = 0;
    size_t edgesAsInside = 0;
    size_t insidePixels = 0;
    for (int y = 0; y < out.height; y++) {
        edgePixels += edges[size_t(y)].size();
        edgesAsInside += size_t(std::count(edges[size_t(y)].begin(), edges[size_t(y)].end(), out.fill[size_t(y)]));
        insidePixels += insides[size_t(y)].size();
    }
    out.outlined = edgesAsInside * 10 < edgePixels && insidePixels * 4 >= edgePixels;
    return out;
}

MadeLetters::MadeLetters(std::shared_ptr<ttf::Font> font, BitmapFontMeasure measure)
    : _font(std::move(font)), _measure(std::move(measure)) {
    // An outlined font's H counts its outline's two rows.
    const int outline = _measure.outlined ? 1 : 0;
    const int capitals = _measure.capitals - 2 * outline;
    if (!_font || !_font->loaded() || capitals <= 0)
        return;
    // The size whose H covers as many rows as the font's, the smallest
    // that does; else the nearest. Sizes are in quarters of a pixel.
    int bestOff = 0;
    for (int quarters = 4; quarters <= _measure.height * 4 * 4; quarters++) {
        const float size = float(quarters) / 4;
        const ttf::Font::Coverage h = _font->letter('H', size);
        const Ink ink = inkOf(h);
        if (ink.empty())
            continue;
        const int off = std::abs(ink.bottom - ink.top + 1 - capitals);
        if (_size == 0 || off < bestOff)
            _size = size, bestOff = off, _baselineRow = _measure.baseline - outline - (h.yoff + ink.bottom);
        if (off == 0)
            break;
    }
}

MadeLetters::~MadeLetters() = default;

const BitmapGlyph *MadeLetters::glyph(uint32_t letter) const {
    auto it = _made.find(letter);
    if (it == _made.end())
        it = _made.emplace(letter, make(letter)).first;
    return it->second ? &*it->second : nullptr;
}

std::optional<BitmapGlyph> MadeLetters::make(uint32_t letter) const {
    if (_size == 0 || !(_font->hasLetter(letter) || _font->composes(letter) || _font->fromFallback(letter)))
        return std::nullopt;
    const ttf::Font::Coverage c = _font->letter(letter, _size);
    const Ink ink = inkOf(c);
    if (ink.empty())
        return std::nullopt;
    const BitmapFontMeasure &m = _measure;
    const int outline = m.outlined ? 1 : 0;
    BitmapGlyph out;
    out.width = m.left + (ink.right - ink.left + 1) + 2 * outline + m.spacing;
    out.height = m.height;
    out.pixels.assign(size_t(out.width) * size_t(out.height), m.clear);
    std::vector<bool> isInk(out.pixels.size(), false);
    for (int y = ink.top; y <= ink.bottom; y++) {
        const int row = _baselineRow + c.yoff + y;
        if (row < 0 || row >= m.height)
            continue;
        for (int x = ink.left; x <= ink.right; x++)
            if (inked(c, x, y)) {
                const bool edge = !inked(c, x - 1, y) || !inked(c, x + 1, y) || !inked(c, x, y - 1) ||
                                  !inked(c, x, y + 1) || row == 0 || row == m.height - 1;
                const size_t at = size_t(row) * size_t(out.width) + size_t(m.left + outline + x - ink.left);
                out.pixels[at] = (edge && !m.outlined ? m.edge : m.fill)[size_t(row)];
                isInk[at] = true;
            }
    }
    if (!m.outlined)
        return out;
    const auto inkAt = [&](int x, int y) {
        return x >= 0 && y >= 0 && x < out.width && y < out.height && isInk[size_t(y) * size_t(out.width) + size_t(x)];
    };
    // Across and down only: Mysteries of the Sith's msgfont16 leaves its letters' corners clear.
    for (int y = 0; y < out.height; y++)
        for (int x = 0; x < out.width; x++)
            if (!inkAt(x, y) && (inkAt(x - 1, y) || inkAt(x + 1, y) || inkAt(x, y - 1) || inkAt(x, y + 1)))
                out.pixels[size_t(y) * size_t(out.width) + size_t(x)] = m.edge[size_t(y)];
    return out;
}

Error packLettersFont(const Archive &pack, std::shared_ptr<ttf::Font> &out) {
    out.reset();
    const std::string name(kPackLettersFont);
    if (!pack.has(name))
        return Error::success();
    std::vector<uint8_t> bytes;
    if (Error e = pack.read(name, bytes))
        return Error::fail("The pack's " + name + " can't be read: " + e.message);
    auto font = std::make_shared<ttf::Font>();
    if (Error e = font->load(std::move(bytes)))
        return Error::fail("The pack's " + name + ": " + e.message);
    out = std::move(font);
    return Error::success();
}

} // namespace reluva
