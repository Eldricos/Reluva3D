// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/botf/formats/font.h"

#include "common/text.h"

#include <algorithm>
#include <cstring>
#include <string>

namespace reluva::botf {

namespace {

constexpr size_t kHeaderSize = 260;
constexpr int kRowLengths[] = {10, 26, 26, 32, 26};

uint32_t rgbaAt(const image::Image &img, int x, int y) {
    uint32_t v;
    std::memcpy(&v, img.pixel(x, y), 4);
    return v;
}

} // namespace

// The sheet's order, read from the glyphs: digits, capitals, small letters,
// the US keyboard's punctuation (unshifted, then shifted), then accented
// letters and symbols. The last glyph is a short dash, taken as the en dash.
const std::array<char32_t, Font::kGlyphs> Font::kCharacters = {
    U'1', U'2', U'3', U'4', U'5', U'6', U'7', U'8', U'9', U'0', U'A', U'B',  U'C', U'D', U'E', U'F',  U'G', U'H',
    U'I', U'J', U'K', U'L', U'M', U'N', U'O', U'P', U'Q', U'R', U'S', U'T',  U'U', U'V', U'W', U'X',  U'Y', U'Z',
    U'a', U'b', U'c', U'd', U'e', U'f', U'g', U'h', U'i', U'j', U'k', U'l',  U'm', U'n', U'o', U'p',  U'q', U'r',
    U's', U't', U'u', U'v', U'w', U'x', U'y', U'z', U'`', U'-', U'=', U'\\', U'[', U']', U';', U'\'', U',', U'.',
    U'/', U'~', U'!', U'@', U'#', U'$', U'%', U'^', U'&', U'*', U'(', U')',  U'_', U'+', U'|', U'{',  U'}', U':',
    U'"', U'<', U'>', U'?', U'ä', U'â', U'à', U'ê', U'è', U'é', U'ï', U'î',  U'ö', U'ô', U'ü', U'ñ',  U'Ç', U'ç',
    U'Ä', U'Ö', U'Ü', U'ß', U'®', U'©', U'™', U'…', U'—', U'¿', U'¡', U'–',
};

Error Font::load(const std::vector<uint8_t> &data) {
    if (data.size() < kHeaderSize + 18)
        return Error::fail("too small for a font");
    _lineHeight = data[0];
    _spaceAdvance = data[2];
    const std::vector<uint8_t> tga(data.begin() + kHeaderSize, data.end());
    if (Error err = image::decode(tga, _sheet))
        return Error::fail("glyph sheet: " + err.message);
    if (_lineHeight < 2 || _sheet.h < _lineHeight * 5 + 1 || _sheet.w < 3)
        return Error::fail("glyph sheet of " + std::to_string(_sheet.w) + "x" + std::to_string(_sheet.h) +
                           " doesn't fit 5 rows of " + std::to_string(_lineHeight));

    // Cells are framed by lines of one colour (the sheet's top row); their
    // inside's corner is the background.
    const uint32_t frame = rgbaAt(_sheet, 1, 0);
    _background = rgbaAt(_sheet, 1, 1);
    int glyph = 0;
    for (int row = 0; row < 5; ++row) {
        const int top = row * _lineHeight + 1;
        const int height = _lineHeight - 1;
        // A column belongs to the frame if it's the frame colour all the way
        // down the row; the cells are the runs between such columns.
        int found = 0;
        int start = -1;
        for (int x = 0; x < _sheet.w; ++x) {
            bool line = true;
            for (int y = top; y < top + height && line; ++y)
                line = rgbaAt(_sheet, x, y) == frame;
            if (!line) {
                if (start < 0)
                    start = x;
                continue;
            }
            if (start >= 0) {
                if (found < kRowLengths[row]) {
                    Glyph &g = _glyphs[size_t(glyph)];
                    g = {start, top, x - start, height, 0};
                    // The game advances by the cell's width and one pixel
                    // more, as the header's advances say for every cell
                    // but the first of rows 2-5 ('A', 'a', '`', 'ä'), a
                    // pixel wider: there the header is a pixel short
                    // (docs/engines/botf/formats/fnt.md).
                    g.advance = x - start + 1;
                    ++glyph;
                }
                ++found;
                start = -1;
            }
        }
        if (found != kRowLengths[row])
            return Error::fail("glyph row " + std::to_string(row + 1) + " has " + std::to_string(found) +
                               " framed cells, not " + std::to_string(kRowLengths[row]));
    }
    _brightest = 1;
    for (const Glyph &g : _glyphs)
        for (int gy = 0; gy < g.h; ++gy)
            for (int gx = 0; gx < g.w; ++gx)
                if (rgbaAt(_sheet, g.x + gx, g.y + gy) != _background) {
                    const uint8_t *p = _sheet.pixel(g.x + gx, g.y + gy);
                    _brightest = std::max({_brightest, int(p[0]), int(p[1]), int(p[2])});
                }
    return Error::success();
}

const Font::Glyph *Font::glyph(char32_t c) const {
    for (size_t i = 0; i < kCharacters.size(); ++i)
        if (kCharacters[i] == c)
            return &_glyphs[i];
    const auto added = _added.find(c);
    return added == _added.end() ? nullptr : &added->second;
}

std::shared_ptr<const BitmapLetters> Font::letters() const {
    auto own = std::make_shared<std::map<uint32_t, BitmapGlyph>>();
    for (size_t i = 0; i < kCharacters.size(); ++i) {
        const Glyph &g = _glyphs[i];
        BitmapGlyph glyph{g.w, g.h, std::vector<uint8_t>(size_t(g.w) * size_t(g.h))};
        for (int y = 0; y < g.h; ++y)
            for (int x = 0; x < g.w; ++x)
                if (rgbaAt(_sheet, g.x + x, g.y + y) != _background) {
                    const uint8_t *p = _sheet.pixel(g.x + x, g.y + y);
                    glyph.pixels[size_t(y) * size_t(g.w) + size_t(x)] =
                        uint8_t(std::max({1, int(p[0]), int(p[1]), int(p[2])}));
                }
        own->emplace(uint32_t(kCharacters[i]), std::move(glyph));
    }
    // A space as wide as it moves the pen, one column of it the gap a glyph leaves.
    const int height = _glyphs.empty() ? 1 : _glyphs[0].h;
    const int width = std::max(1, _spaceAdvance - 1);
    own->emplace(uint32_t(' '), BitmapGlyph{width, height, std::vector<uint8_t>(size_t(width) * size_t(height))});
    return std::make_shared<BitmapLetters>([own](uint32_t letter) -> const BitmapGlyph * {
        const auto it = own->find(letter);
        return it == own->end() ? nullptr : &it->second;
    });
}

bool Font::hasSmallLetters() const {
    const Glyph *a = glyph(U'a');
    for (int y = 0; a && y < a->h; ++y)
        for (int x = 0; x < a->w; ++x)
            if (rgbaAt(_sheet, a->x + x, a->y + y) != _background)
                return true;
    return false;
}

void Font::addLetters(const std::map<char32_t, BitmapGlyph> &added) {
    std::vector<std::pair<char32_t, const BitmapGlyph *>> fresh;
    int width = 0;
    for (const auto &[letter, drawn] : added)
        if (!glyph(letter) && drawn.width > 0) {
            fresh.emplace_back(letter, &drawn);
            width += drawn.width + 1;
        }
    if (fresh.empty())
        return;
    // A row of cells below the sheet, a cell's height, each its glyph's
    // width and a column between.
    const int height = glyphHeight();
    const int top = _sheet.h;
    image::Image sheet{std::max(_sheet.w, width), top + height,
                       std::vector<uint8_t>(size_t(std::max(_sheet.w, width)) * size_t(top + height) * 4)};
    for (int y = 0; y < sheet.h; ++y)
        for (int x = 0; x < sheet.w; ++x)
            std::memcpy(
                sheet.pixel(x, y),
                y < _sheet.h && x < _sheet.w ? _sheet.pixel(x, y) : reinterpret_cast<const uint8_t *>(&_background), 4);
    uint8_t background[4];
    std::memcpy(background, &_background, 4);
    int left = 0;
    for (const auto &[letter, drawn] : fresh) {
        for (int y = 0; y < height && y < drawn->height; ++y)
            for (int x = 0; x < drawn->width; ++x) {
                const int v = drawn->pixels[size_t(y) * size_t(drawn->width) + size_t(x)];
                if (!v)
                    continue;
                // As bright as the font's own glyphs are at full, not the background.
                uint8_t grey = uint8_t(std::max(1, v * _brightest / 255));
                if (grey == background[0] && grey == background[1] && grey == background[2])
                    grey = grey < 255 ? grey + 1 : grey - 1;
                uint8_t *p = sheet.pixel(left + x, top + y);
                p[0] = p[1] = p[2] = grey;
                p[3] = 255;
            }
        _added[letter] = {left, top, drawn->width, height, drawn->width + 1};
        left += drawn->width + 1;
    }
    _sheet = std::move(sheet);
}

int Font::measure(std::string_view utf8) const {
    int w = 0;
    for (size_t i = 0; i < utf8.size();) {
        const Glyph *g = glyph(text::nextUtf8(utf8, i));
        w += g ? g->advance : _spaceAdvance;
    }
    return w;
}

int Font::draw(Surface &s, int x, int y, std::string_view utf8, std::optional<Color> tint, int scale) const {
    return drawImpl(s, x, y, utf8, tint, false, scale);
}

int Font::drawInColor(Surface &s, int x, int y, std::string_view utf8, Color color) const {
    return drawImpl(s, x, y, utf8, color, true, 1);
}

int Font::drawImpl(Surface &s, int x, int y, std::string_view utf8, std::optional<Color> tint, bool shaded,
                   int scale) const {
    for (size_t i = 0; i < utf8.size();) {
        const Glyph *g = glyph(text::nextUtf8(utf8, i));
        if (!g) {
            x += _spaceAdvance * scale;
            continue;
        }
        // The cell's last row isn't drawn: the game leaves it out, as
        // screenshots show under 'g' and 'y' (docs/engines/botf/formats/fnt.md).
        for (int gy = 0; gy < g->h - 1; ++gy)
            for (int gx = 0; gx < g->w; ++gx) {
                if (rgbaAt(_sheet, g->x + gx, g->y + gy) == _background)
                    continue;
                const uint8_t *p = _sheet.pixel(g->x + gx, g->y + gy);
                uint8_t c[3] = {p[0], p[1], p[2]};
                if (tint && shaded) {
                    const int v = std::max({c[0], c[1], c[2]});
                    c[0] = uint8_t(std::min(255, tint->r * v / _brightest));
                    c[1] = uint8_t(std::min(255, tint->g * v / _brightest));
                    c[2] = uint8_t(std::min(255, tint->b * v / _brightest));
                } else if (tint) {
                    c[0] = uint8_t(c[0] * tint->r / 255);
                    c[1] = uint8_t(c[1] * tint->g / 255);
                    c[2] = uint8_t(c[2] * tint->b / 255);
                }
                for (int sy = 0; sy < scale; ++sy)
                    for (int sx = 0; sx < scale; ++sx) {
                        const int px = x + gx * scale + sx;
                        const int py = y + gy * scale + sy;
                        if (px < 0 || py < 0 || px >= s.w || py >= s.h)
                            continue;
                        uint8_t *d = s.row(py) + size_t(px) * 4;
                        d[0] = c[0];
                        d[1] = c[1];
                        d[2] = c[2];
                        d[3] = 255;
                    }
            }
        x += g->advance * scale;
    }
    return x;
}

std::vector<std::string> Font::wrap(std::string_view utf8, int width) const {
    std::vector<std::string> lines;
    std::string line;
    size_t start = 0;
    while (start <= utf8.size()) {
        size_t end = utf8.find('\n', start);
        if (end == std::string_view::npos)
            end = utf8.size();
        const std::string_view paragraph = utf8.substr(start, end - start);
        line.clear();
        size_t w = 0;
        while (w < paragraph.size()) {
            size_t space = paragraph.find(' ', w);
            if (space == std::string_view::npos)
                space = paragraph.size();
            const std::string_view word = paragraph.substr(w, space - w);
            const std::string candidate = line.empty() ? std::string(word) : line + " " + std::string(word);
            // A word fits when the space after it does too; the last word
            // of a paragraph has none (the empire screen's descriptions).
            const int after = space < paragraph.size() ? _spaceAdvance : 0;
            if (!line.empty() && measure(candidate) + after > width) {
                lines.push_back(line);
                line = std::string(word);
            } else {
                line = candidate;
            }
            w = space + 1;
        }
        lines.push_back(line);
        start = end + 1;
    }
    return lines;
}

} // namespace reluva::botf
