// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/formats/fif.h"

#include "engines/newworlds/formats/paths.h"
#include "common/text.h"
#include "engines/newworlds/formats/bytes.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/formats/texture.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace reluva::newworlds {

namespace {

constexpr size_t kHeaderSize = 24; // "FONTPROP", u16 first, u16 count, u32 size, u32 height, u32 ?
constexpr size_t kGlyphSize = 16;  // u32 x, y, width, height

using bytes::s32;

bool endsWith(const std::string &s, std::string_view suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

} // namespace

Error parseFif(const std::vector<uint8_t> &data, GameFont &out) {
    if (data.size() < kHeaderSize || std::memcmp(data.data(), "FONTPROP", 8) != 0)
        return Error::fail("not a FONTPROP font");
    out.first = bytes::u16(data, 8);
    const size_t count = bytes::u16(data, 10);
    out.size = s32(data, 12);
    out.lineHeight = s32(data, 16);
    if (data.size() != kHeaderSize + count * kGlyphSize)
        return Error::fail("font of " + std::to_string(count) + " glyphs is " + std::to_string(data.size()) +
                           " bytes, not " + std::to_string(kHeaderSize + count * kGlyphSize));
    out.glyphs.clear();
    for (size_t i = 0; i < count; ++i) {
        const size_t o = kHeaderSize + i * kGlyphSize;
        GameFont::Glyph g{s32(data, o), s32(data, o + 4), s32(data, o + 8), s32(data, o + 12)};
        if (g.x < 0 || g.y < 0 || g.width < 0 || g.height < 0)
            return Error::fail("glyph " + std::to_string(out.first + i) + " has a negative position or size");
        out.glyphs.push_back(g);
    }
    return Error::success();
}

Error setFontImage(const std::vector<uint8_t> &fbp, GameFont &font) {
    Texture t;
    if (Error err = decodeTexture(fbp, t))
        return err;
    for (const GameFont::Glyph &g : font.glyphs)
        if (g.height > 0 && (int64_t(g.x) + g.width > t.width || int64_t(g.y) + g.height > t.height)) // (no overflow)
            return Error::fail("a glyph lies outside the " + std::to_string(t.width) + "x" + std::to_string(t.height) +
                               " image");
    font.imageWidth = t.width;
    font.imageHeight = t.height;
    font.coverage.resize(size_t(t.width) * size_t(t.height));
    for (size_t i = 0; i < font.coverage.size(); ++i)
        font.coverage[i] = std::max({t.rgba[i * 4], t.rgba[i * 4 + 1], t.rgba[i * 4 + 2]});
    return Error::success();
}

const GameFont::Glyph *GameFont::glyph(uint32_t codePoint) const {
    auto own = [&](uint32_t c) -> const Glyph * {
        if (c < first || c - first >= glyphs.size() || glyphs[c - first].height == 0)
            return nullptr;
        return &glyphs[c - first];
    };
    if (const Glyph *g = own(codePoint))
        return g;
    if (const auto it = added.find(codePoint); it != added.end())
        return &it->second;
    if (const Glyph *g = own(text::toLatin1(codePoint)))
        return g;
    return own('?');
}

std::shared_ptr<const BitmapLetters> GameFont::letters() const {
    // Copies, so the letters outlive a font moved or added to.
    std::map<uint32_t, BitmapGlyph> own;
    std::array<size_t, 256> counts{};
    for (size_t i = 0; i < glyphs.size(); ++i) {
        const Glyph &g = glyphs[i];
        if (g.height == 0 || coverage.empty())
            continue;
        BitmapGlyph b{g.width, g.height, {}};
        b.pixels.reserve(size_t(g.width) * size_t(g.height));
        for (int y = 0; y < g.height; ++y)
            for (int x = 0; x < g.width; ++x)
                b.pixels.push_back(coverage[size_t(g.y + y) * size_t(imageWidth) + size_t(g.x + x)]);
        for (const uint8_t v : b.pixels)
            ++counts[v];
        own.emplace(first + uint32_t(i), std::move(b));
    }
    // What its cells hold where nothing is drawn: fe5pt's are 1, not 0.
    const auto clear = uint8_t(std::max_element(counts.begin(), counts.end()) - counts.begin());
    return std::make_shared<BitmapLetters>(
        [own = std::move(own)](uint32_t letter) -> const BitmapGlyph * {
            const auto it = own.find(letter);
            return it == own.end() ? nullptr : &it->second;
        },
        clear);
}

void GameFont::addLetters(const std::map<uint32_t, BitmapGlyph> &letters) {
    int x = 0;
    int y = imageHeight;
    int rowHeight = 0;
    std::vector<std::pair<Glyph, const BitmapGlyph *>> placed;
    for (const auto &[letter, b] : letters) {
        const bool own = letter >= first && letter - first < glyphs.size() && glyphs[letter - first].height > 0;
        if (own || added.count(letter) || b.width <= 0 || b.height <= 0 ||
            b.pixels.size() != size_t(b.width) * size_t(b.height))
            continue;
        if (x > 0 && x + b.width > std::max(imageWidth, b.width)) {
            x = 0;
            y += rowHeight + 1;
            rowHeight = 0;
        }
        const Glyph g{x, y, b.width, b.height};
        added.emplace(letter, g);
        placed.emplace_back(g, &b);
        x += b.width + 1;
        rowHeight = std::max(rowHeight, b.height);
    }
    if (placed.empty())
        return;
    int width = imageWidth;
    for (const auto &[g, b] : placed)
        width = std::max(width, g.x + g.width);
    std::vector<uint8_t> grown(size_t(width) * size_t(y + rowHeight), 0);
    for (int row = 0; row < imageHeight; ++row)
        std::copy_n(coverage.begin() + std::ptrdiff_t(size_t(row) * size_t(imageWidth)), imageWidth,
                    grown.begin() + std::ptrdiff_t(size_t(row) * size_t(width)));
    for (const auto &[g, b] : placed)
        for (int row = 0; row < g.height; ++row)
            std::copy_n(b->pixels.begin() + std::ptrdiff_t(size_t(row) * size_t(g.width)), g.width,
                        grown.begin() + std::ptrdiff_t(size_t(g.y + row) * size_t(width) + size_t(g.x)));
    coverage = std::move(grown);
    imageWidth = width;
    imageHeight = y + rowHeight;
}

int GameFont::textWidth(std::string_view utf8) const {
    int w = 0;
    for (size_t i = 0; i < utf8.size();)
        if (const Glyph *g = glyph(text::nextUtf8(utf8, i)))
            w += g->width;
    return w;
}

std::vector<std::string> wrapText(const GameFont *font, std::string_view text, int width) {
    std::vector<std::string> lines;
    std::string line;
    size_t i = 0;
    while (i < text.size()) {
        const size_t space = std::min(text.find(' ', i), text.size());
        const std::string word(text.substr(i, space - i));
        const std::string next = line.empty() ? word : line + " " + word;
        if (!line.empty() && font && font->textWidth(next) > width) {
            lines.push_back(line);
            line = word;
        } else {
            line = next;
        }
        i = space + 1;
    }
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

int GameFont::drawText(Surface &surface, int x, int y, std::string_view utf8, Color color, int scale) const {
    if (surface.format != PixelFormat::kRGBA32 || coverage.empty())
        return x;
    for (size_t i = 0; i < utf8.size();) {
        const Glyph *g = glyph(text::nextUtf8(utf8, i));
        if (!g)
            continue;
        for (int gy = 0; gy < g->height; ++gy)
            for (int gx = 0; gx < g->width; ++gx) {
                const int c = coverage[size_t(g->y + gy) * size_t(imageWidth) + size_t(g->x + gx)];
                if (c == 0)
                    continue;
                for (int dy = 0; dy < scale; ++dy)
                    for (int dx = 0; dx < scale; ++dx) {
                        const int px = x + gx * scale + dx;
                        const int py = y + gy * scale + dy;
                        if (px < 0 || py < 0 || px >= surface.w || py >= surface.h)
                            continue;
                        uint8_t *p = surface.row(py) + px * 4;
                        p[0] = uint8_t(p[0] + (color.r - p[0]) * c / 255);
                        p[1] = uint8_t(p[1] + (color.g - p[1]) * c / 255);
                        p[2] = uint8_t(p[2] + (color.b - p[2]) * c / 255);
                    }
            }
        x += g->width * scale;
    }
    return x;
}

namespace {

std::function<void(GameFont &)> &fontLettering() {
    static std::function<void(GameFont &)> lettering;
    return lettering;
}

} // namespace

void setFontLettering(std::function<void(GameFont &)> lettering) {
    fontLettering() = std::move(lettering);
}

std::vector<GameFont> loadGameFonts(const Archives &archives) {
    std::vector<GameFont> fonts;
    for (const auto &cat : archives)
        for (const CatEntry &e : cat->entries()) {
            if (e.container || !endsWith(e.name, ".fif"))
                continue;
            const std::string stem = e.name.substr(0, e.name.size() - 4);
            if (std::any_of(fonts.begin(), fonts.end(), [&](const GameFont &f) { return f.name == stem; }))
                continue;
            const CatEntry *image = cat->find(stem + ".fbp");
            std::vector<uint8_t> fif;
            std::vector<uint8_t> fbp;
            GameFont font;
            if (!image || cat->read(e, fif) || cat->read(*image, fbp) || parseFif(fif, font) || setFontImage(fbp, font))
                continue;
            font.name = stem;
            font.archive = fs::toUtf8(cat->path().filename());
            if (fontLettering())
                fontLettering()(font);
            fonts.push_back(std::move(font));
        }
    return fonts;
}

} // namespace reluva::newworlds
