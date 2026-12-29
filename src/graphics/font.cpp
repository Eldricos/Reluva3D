// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/font.h"
#include "common/text.h"
#include "graphics/draw.h"

#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <utility>

namespace reluva::font {

namespace {

constexpr int kW = kGlyphColumns;
constexpr int kH = kGlyphRows;

// Each glyph's rows, top to bottom, separated by spaces; rows left out at
// the end are blank. '#' is set.
constexpr const char *kGlyphs[95] = {
    "",                                                      // space
    "..#.. ..#.. ..#.. ..#.. ..#.. ..... ..#..",             // !
    ".#.#. .#.#.",                                           // "
    ".#.#. .#.#. ##### .#.#. ##### .#.#. .#.#.",             // #
    "..#.. .#### #.#.. .###. ..#.# ####. ..#..",             // $
    "##..# ##..# ...#. ..#.. .#... #..## #..##",             // %
    ".##.. #..#. #.#.. .#... #.#.# #..#. .##.#",             // &
    "..#.. ..#..",                                           // '
    "...#. ..#.. .#... .#... .#... ..#.. ...#.",             // (
    ".#... ..#.. ...#. ...#. ...#. ..#.. .#...",             // )
    "..... ..#.. #.#.# .###. #.#.# ..#..",                   // *
    "..... ..#.. ..#.. ##### ..#.. ..#..",                   // +
    "..... ..... ..... ..... ..... ..#.. ..#.. .#...",       // ,
    "..... ..... ..... #####",                               // -
    "..... ..... ..... ..... ..... ..... ..#..",             // .
    "....# ....# ...#. ..#.. .#... #.... #....",             // /
    ".###. #...# #..## #.#.# ##..# #...# .###.",             // 0
    "..#.. .##.. ..#.. ..#.. ..#.. ..#.. .###.",             // 1
    ".###. #...# ....# ...#. ..#.. .#... #####",             // 2
    "##### ...#. ..#.. ...#. ....# #...# .###.",             // 3
    "...#. ..##. .#.#. #..#. ##### ...#. ...#.",             // 4
    "##### #.... ####. ....# ....# #...# .###.",             // 5
    "..##. .#... #.... ####. #...# #...# .###.",             // 6
    "##### ....# ...#. ..#.. .#... .#... .#...",             // 7
    ".###. #...# #...# .###. #...# #...# .###.",             // 8
    ".###. #...# #...# .#### ....# ...#. .##..",             // 9
    "..... ..... ..#.. ..... ..... ..#..",                   // :
    "..... ..... ..#.. ..... ..... ..#.. ..#.. .#...",       // ;
    "...#. ..#.. .#... #.... .#... ..#.. ...#.",             // <
    "..... ..... ##### ..... #####",                         // =
    ".#... ..#.. ...#. ....# ...#. ..#.. .#...",             // >
    ".###. #...# ....# ...#. ..#.. ..... ..#..",             // ?
    ".###. #...# ....# .##.# #.#.# #.#.# .###.",             // @
    ".###. #...# #...# ##### #...# #...# #...#",             // A
    "####. #...# #...# ####. #...# #...# ####.",             // B
    ".###. #...# #.... #.... #.... #...# .###.",             // C
    "###.. #..#. #...# #...# #...# #..#. ###..",             // D
    "##### #.... #.... ####. #.... #.... #####",             // E
    "##### #.... #.... ####. #.... #.... #....",             // F
    ".###. #...# #.... #.### #...# #...# .####",             // G
    "#...# #...# #...# ##### #...# #...# #...#",             // H
    ".###. ..#.. ..#.. ..#.. ..#.. ..#.. .###.",             // I
    "..### ...#. ...#. ...#. ...#. #..#. .##..",             // J
    "#...# #..#. #.#.. ##... #.#.. #..#. #...#",             // K
    "#.... #.... #.... #.... #.... #.... #####",             // L
    "#...# ##.## #.#.# #.#.# #...# #...# #...#",             // M
    "#...# #...# ##..# #.#.# #..## #...# #...#",             // N
    ".###. #...# #...# #...# #...# #...# .###.",             // O
    "####. #...# #...# ####. #.... #.... #....",             // P
    ".###. #...# #...# #...# #.#.# #..#. .##.#",             // Q
    "####. #...# #...# ####. #.#.. #..#. #...#",             // R
    ".#### #.... #.... .###. ....# ....# ####.",             // S
    "##### ..#.. ..#.. ..#.. ..#.. ..#.. ..#..",             // T
    "#...# #...# #...# #...# #...# #...# .###.",             // U
    "#...# #...# #...# #...# #...# .#.#. ..#..",             // V
    "#...# #...# #...# #.#.# #.#.# #.#.# .#.#.",             // W
    "#...# #...# .#.#. ..#.. .#.#. #...# #...#",             // X
    "#...# #...# .#.#. ..#.. ..#.. ..#.. ..#..",             // Y
    "##### ....# ...#. ..#.. .#... #.... #####",             // Z
    ".###. .#... .#... .#... .#... .#... .###.",             // [
    "#.... #.... .#... ..#.. ...#. ....# ....#",             // backslash
    ".###. ...#. ...#. ...#. ...#. ...#. .###.",             // ]
    "..#.. .#.#. #...#",                                     // ^
    "..... ..... ..... ..... ..... ..... #####",             // _
    ".#... ..#..",                                           // `
    "..... ..... .###. ....# .#### #...# .####",             // a
    "#.... #.... #.##. ##..# #...# #...# ####.",             // b
    "..... ..... .###. #.... #.... #...# .###.",             // c
    "....# ....# .##.# #..## #...# #...# .####",             // d
    "..... ..... .###. #...# ##### #.... .###.",             // e
    "..##. .#..# .#... ###.. .#... .#... .#...",             // f
    "..... ..... .#### #...# #...# #...# .#### ....# .###.", // g
    "#.... #.... #.##. ##..# #...# #...# #...#",             // h
    "..#.. ..... .##.. ..#.. ..#.. ..#.. .###.",             // i
    "...#. ..... ..##. ...#. ...#. ...#. ...#. #..#. .##..", // j
    "#.... #.... #..#. #.#.. ##... #.#.. #..#.",             // k
    ".##.. ..#.. ..#.. ..#.. ..#.. ..#.. .###.",             // l
    "..... ..... ##.#. #.#.# #.#.# #.#.# #.#.#",             // m
    "..... ..... #.##. ##..# #...# #...# #...#",             // n
    "..... ..... .###. #...# #...# #...# .###.",             // o
    "..... ..... ####. #...# #...# #...# ####. #.... #....", // p
    "..... ..... .#### #...# #...# #...# .#### ....# ....#", // q
    "..... ..... #.##. ##..# #.... #.... #....",             // r
    "..... ..... .###. #.... .###. ....# ####.",             // s
    ".#... .#... ###.. .#... .#... .#..# ..##.",             // t
    "..... ..... #...# #...# #...# #..## .##.#",             // u
    "..... ..... #...# #...# #...# .#.#. ..#..",             // v
    "..... ..... #...# #...# #.#.# #.#.# .#.#.",             // w
    "..... ..... #...# .#.#. ..#.. .#.#. #...#",             // x
    "..... ..... #...# #...# #...# #...# .#### ....# .###.", // y
    "..... ..... ##### ...#. ..#.. .#... #####",             // z
    "...#. ..#.. ..#.. .#... ..#.. ..#.. ...#.",             // {
    "..#.. ..#.. ..#.. ..#.. ..#.. ..#.. ..#..",             // |
    ".#... ..#.. ..#.. ...#. ..#.. ..#.. .#...",             // }
    "..... ..... .#... #.#.# ...#.",                         // ~
};

// The glyphs as bits, one u8 per row (bit 4 the left column).
using Bitmap = Glyph;
const std::array<Bitmap, 95> &bitmaps() {
    static const std::array<Bitmap, 95> kTable = [] {
        std::array<Bitmap, 95> t{};
        for (size_t g = 0; g < 95; ++g) {
            int row = 0;
            int col = 0;
            for (const char *p = kGlyphs[g]; *p && row < kH; ++p) {
                if (*p == ' ') {
                    ++row, col = 0;
                    continue;
                }
                if (*p == '#' && col < kW)
                    t[g][size_t(row)] |= uint8_t(0x10 >> col);
                ++col;
            }
        }
        return t;
    }();
    return kTable;
}

// The fallback for code points without a glyph of their own.
char asAscii(uint32_t cp) {
    cp = text::toLatin1(cp);
    if (cp >= 32 && cp < 127)
        return char(cp);
    switch (cp) {
    case 0xa0:
        return ' ';
    case 0xb4:
        return '\'';
    case 0xb7:
        return '*'; // and bullets, which become middle dots
    case 0xd7:
        return 'x';
    default:
        break;
    }
    // Latin-1 letters without their accents.
    static const char kLatin1[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    static_assert(sizeof kLatin1 == 0x40 + 1);
    if (cp >= 0xc0 && cp <= 0xff)
        return kLatin1[cp - 0xc0];
    return '?';
}

std::optional<Bitmap> ownGlyph(uint32_t cp) {
    if (cp >= 32 && cp < 127)
        return bitmaps()[size_t(cp - 32)];
    struct Accent {
        std::u32string_view letters;
        std::string_view bases;
        uint8_t top;
        uint8_t bottom;
    };
    constexpr Accent kAccents[] = {
        {U"ÀÈÌÒÙàèìòù", "AEIOUaeiou", 0b01000, 0b00100},
        {U"ÁÉÍÓÚÝáéíóúý", "AEIOUYaeiouy", 0b00010, 0b00100},
        {U"ÂÊÎÔÛâêîôû", "AEIOUaeiou", 0b00100, 0b01010},
        {U"ÄËÏÖÜŸäëïöüÿ", "AEIOUYaeiouy", 0b00000, 0b01010},
        {U"ÃÑÕãñõ", "ANOano", 0b01010, 0b10100},
        {U"Åå", "Aa", 0b00100, 0b01010},
        {U"ŠŽšž", "SZsz", 0b01010, 0b00100},
    };
    for (const auto &accent : kAccents) {
        const size_t at = accent.letters.find(char32_t(cp));
        if (at == std::u32string_view::npos)
            continue;
        const char base = accent.bases[at];
        Bitmap glyph = bitmaps()[size_t(base - 32)];
        if (base >= 'A' && base <= 'Z') {
            // Leave the letter's baseline in place while making room above the cap.
            glyph = {0, 0, glyph[0], glyph[1], glyph[3], glyph[5], glyph[6]};
        }
        glyph[0] = accent.top;
        glyph[1] = accent.bottom;
        return glyph;
    }
    if (cp == U'Ç' || cp == U'ç') {
        auto glyph = bitmaps()[size_t((cp == U'Ç' ? 'C' : 'c') - 32)];
        glyph[7] = 0b00100;
        glyph[8] = 0b01000;
        return glyph;
    }
    switch (cp) {
    case U'ß':
    case U'ẞ':
        return Bitmap{0b01100, 0b10010, 0b10010, 0b10100, 0b10010, 0b10001, 0b10010, 0b01100};
    case U'Œ':
        return Bitmap{0b01111, 0b10100, 0b10100, 0b10110, 0b10100, 0b10100, 0b01111};
    case U'œ':
        return Bitmap{0, 0, 0b01110, 0b10101, 0b10111, 0b10100, 0b01111};
    case U'Æ':
        return Bitmap{0b01111, 0b10100, 0b10100, 0b11110, 0b10100, 0b10100, 0b10111};
    case U'æ':
        return Bitmap{0, 0, 0b01010, 0b00101, 0b01111, 0b10100, 0b01111};
    default:
        return std::nullopt;
    }
}

// The letters a translation brings (setExtraLetters).
ExtraLetters &extraLetters() {
    static ExtraLetters letters;
    return letters;
}

// `with`: the letters to draw where the font has none, else setExtraLetters's.
Bitmap glyphFor(uint32_t cp, const ExtraLetters *with = nullptr) {
    if (const auto own = ownGlyph(cp))
        return *own;
    if (const ExtraLetters &extra = with ? *with : extraLetters())
        if (const auto glyph = extra(cp))
            return *glyph;
    return bitmaps()[size_t(asAscii(cp) - 32)];
}

std::array<int, 2> proportionalSpacing(const Bitmap &glyph) {
    int ink = 0;
    for (const uint8_t row : glyph)
        ink |= row;
    if (!ink)
        return {0, 3};
    int left = 0;
    int right = kW - 1;
    while (!(ink & (0x10 >> left)))
        ++left;
    while (!(ink & (0x10 >> right)))
        --right;
    return {left, right - left + 2};
}

std::array<int, 2> glyphSpacing(uint32_t cp, const Bitmap &glyph, Spacing spacing) {
    if (spacing == Spacing::kFixed || (spacing == Spacing::kTabular && cp >= '0' && cp <= '9'))
        return {0, kAdvance};
    return proportionalSpacing(glyph);
}

Bitmap rasterGlyph(uint32_t cp, Face face, const ExtraLetters *with = nullptr) {
    if (face == Face::kDesktop) {
        switch (cp) {
        case 'I':
            return {0b010, 0b010, 0b010, 0b010, 0b010, 0b010, 0b010};
        case 'i':
            return {0, 0b010, 0, 0b010, 0b010, 0b010, 0b010};
        case 'l':
            return {0b100, 0b100, 0b100, 0b100, 0b100, 0b100, 0b110};
        case 't':
            return {0, 0b01000, 0b11100, 0b01000, 0b01000, 0b01000, 0b00110};
        default:
            break;
        }
    }
    return glyphFor(cp, with);
}

// These digits reach a ten-pixel cap height without doubling strokes.
constexpr std::array<std::array<uint8_t, 10>, 10> kDesktopDigits{{
    {0x1e, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x1e},
    {0x04, 0x0c, 0x14, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
    {0x1e, 0x21, 0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x3f},
    {0x1e, 0x21, 0x01, 0x01, 0x0e, 0x01, 0x01, 0x01, 0x21, 0x1e},
    {0x02, 0x06, 0x0a, 0x0a, 0x12, 0x12, 0x22, 0x3f, 0x02, 0x02},
    {0x3f, 0x20, 0x20, 0x20, 0x3e, 0x01, 0x01, 0x01, 0x21, 0x1e},
    {0x0e, 0x10, 0x20, 0x20, 0x3e, 0x21, 0x21, 0x21, 0x21, 0x1e},
    {0x3f, 0x01, 0x02, 0x02, 0x04, 0x04, 0x08, 0x08, 0x10, 0x10},
    {0x1e, 0x21, 0x21, 0x21, 0x1e, 0x21, 0x21, 0x21, 0x21, 0x1e},
    {0x1e, 0x21, 0x21, 0x21, 0x21, 0x1f, 0x01, 0x01, 0x02, 0x1c},
}};

int rasterAdvance(int step, int advance, bool bold) {
    return std::max(1, (step * advance + kAdvance / 2) / kAdvance) + int(bold);
}

int measureWith(const RasterFont &font, std::string_view utf8, const ExtraLetters *letters) {
    int64_t width = 0;
    for (size_t i = 0; i < utf8.size();) {
        const uint32_t cp = text::nextUtf8(utf8, i);
        const auto [left, step] = glyphSpacing(cp, rasterGlyph(cp, font.face, letters), font.spacing);
        width += rasterAdvance(step, font.advance, font.weight == Weight::kBold && cp != ' ');
    }
    return int(std::min<int64_t>(width, std::numeric_limits<int>::max()));
}

} // namespace

std::optional<Glyph> fontGlyph(uint32_t letter) {
    return ownGlyph(letter);
}

void setExtraLetters(ExtraLetters letters) {
    extraLetters() = std::move(letters);
}

int RasterFont::inkHeight() const {
    return (kH * capHeight + kCapHeight / 2) / kCapHeight;
}

int RasterFont::measure(std::string_view utf8) const {
    return measureWith(*this, utf8, nullptr);
}

int RasterFont::measure(std::string_view utf8, const ExtraLetters &letters) const {
    return measureWith(*this, utf8, &letters);
}

void RasterFont::draw(Surface &surface, int x, int y, std::string_view utf8, Color color, Rect clip) const {
    clip.clip({0, 0, surface.w, surface.h});
    if (surface.format != PixelFormat::kRGBA32 || clip.isEmpty() || capHeight <= 0 || advance <= 0)
        return;
    const std::array<uint8_t, 4> rgba{color.r, color.g, color.b, 255};
    int64_t origin = x;
    for (size_t i = 0; i < utf8.size() && origin < clip.right;) {
        const uint32_t cp = text::nextUtf8(utf8, i);
        const Bitmap glyph = rasterGlyph(cp, face);
        const auto [left, step] = glyphSpacing(cp, glyph, spacing);
        const bool bold = weight == Weight::kBold && cp != ' ';
        const int next = rasterAdvance(step, advance, bold);
        const bool tallDigit = face == Face::kDesktop && spacing == Spacing::kTabular && cp >= '0' && cp <= '9';
        const int sourceWidth = tallDigit ? 6 : step - 1;
        const int cell = tallDigit ? 7 : kAdvance;
        const int width = std::max(1, (sourceWidth * advance + cell / 2) / cell);
        const int sourceCap = tallDigit ? 10 : kCapHeight;
        const int mask = tallDigit ? 0x40 : 0x20;
        const int height = tallDigit ? capHeight : inkHeight();
        for (int py = std::max(y, clip.top); py < clip.bottom && int64_t(py) < int64_t(y) + height; ++py) {
            const auto row = size_t((2 * (int64_t(py) - y) + 1) * sourceCap / (2 * capHeight));
            const uint8_t ink = tallDigit ? kDesktopDigits[cp - '0'][row] : glyph[row];
            for (int64_t px = std::max<int64_t>(origin, clip.left - int(bold)); px < clip.right && px < origin + width;
                 ++px) {
                const int64_t column = px - origin;
                // A narrow glyph keeps strokes from each source column in the merged pixel.
                const int first = left + (width < sourceWidth ? int((column * sourceWidth + width / 2) / width)
                                                              : int((2 * column + 1) * sourceWidth / (2 * width)));
                const int last =
                    width < sourceWidth ? left + int(((column + 1) * sourceWidth + width / 2) / width) : first + 1;
                if (ink & ((mask >> first) - (mask >> last))) {
                    if (px >= clip.left)
                        std::copy(rgba.begin(), rgba.end(), surface.row(py) + px * 4);
                    if (bold && px + 1 < clip.right)
                        std::copy(rgba.begin(), rgba.end(), surface.row(py) + (px + 1) * 4);
                }
            }
        }
        origin += next;
    }
}

size_t length(std::string_view utf8) {
    size_t n = 0;
    for (size_t i = 0; i < utf8.size(); ++n)
        text::nextUtf8(utf8, i);
    return n;
}

std::string column(std::string_view utf8, size_t width, bool cut) {
    std::string out(cut ? utf8.substr(0, text::utf8PrefixBytes(utf8, width)) : utf8);
    out.append(width - std::min(width, length(out)), ' ');
    return out;
}

std::vector<std::string> wrapWords(std::string_view utf8, size_t room) {
    std::vector<std::string> lines;
    std::string now;
    size_t at = 0;
    while (at < utf8.size()) {
        size_t end = utf8.find(' ', at);
        if (end == std::string_view::npos)
            end = utf8.size();
        const std::string_view word = utf8.substr(at, end - at);
        if (!now.empty() && length(now) + 1 + length(word) > room) {
            lines.push_back(now);
            now.clear();
        }
        now += (now.empty() ? "" : " ") + std::string(word);
        at = end + 1;
    }
    if (!now.empty())
        lines.push_back(now);
    return lines;
}

int measureProportionalText(std::string_view utf8) {
    int width = 0;
    for (size_t i = 0; i < utf8.size();) {
        width += proportionalSpacing(glyphFor(text::nextUtf8(utf8, i)))[1];
    }
    return width;
}

int drawText(Surface &surface, int x, int y, std::string_view utf8, Color color, int scale, Spacing spacing) {
    if (surface.format != PixelFormat::kRGBA32)
        return x;
    for (size_t i = 0; i < utf8.size();) {
        const uint32_t cp = text::nextUtf8(utf8, i);
        const Bitmap glyph = glyphFor(cp);
        const auto [left, advance] = glyphSpacing(cp, glyph, spacing);
        for (int row = 0; row < kH; ++row)
            for (int col = 0; col < kW; ++col) {
                if (!(glyph[size_t(row)] & (0x10 >> col)))
                    continue;
                for (int dy = 0; dy < scale; ++dy)
                    for (int dx = 0; dx < scale; ++dx) {
                        const int px = x + (col - left) * scale + dx;
                        const int py = y + row * scale + dy;
                        if (px < 0 || py < 0 || px >= surface.w || py >= surface.h)
                            continue;
                        uint8_t *p = surface.row(py) + px * 4;
                        p[0] = color.r, p[1] = color.g, p[2] = color.b, p[3] = 255;
                    }
            }
        x += advance * scale;
    }
    return x;
}

} // namespace reluva::font
