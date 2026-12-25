// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/formats/font.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <utility>

namespace reluva::paganitzu {

namespace {

constexpr int kFarthest = 32767; // from (0, 0): BASIC counts in 16 bits

/** A string's commands, one after another. */
class Commands {
public:
    explicit Commands(std::string_view text) : _text(text) {}

    char take() {
        const char c = peek();
        if (c)
            ++_at;
        return c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
    }
    /** The number that follows, if one does. */
    std::optional<int> number() {
        if (peek() < '0' || peek() > '9')
            return std::nullopt;
        int value = 0;
        while (peek() >= '0' && peek() <= '9')
            value = std::min(value * 10 + (take() - '0'), kFarthest);
        return value;
    }
    /** The sign that follows, "+" or "-"; 0 for none. */
    char sign() { return peek() == '+' || peek() == '-' ? take() : char(0); }

private:
    char peek() {
        while (_at < _text.size() && (_text[_at] == ' ' || _text[_at] == ';'))
            ++_at;
        return _at < _text.size() ? _text[_at] : char(0);
    }

    std::string_view _text;
    size_t _at = 0;
};

/** A command's direction, or none for one that isn't a move. */
std::optional<Point> direction(char command) {
    switch (command) {
    case 'U':
        return Point(0, -1);
    case 'D':
        return Point(0, 1);
    case 'L':
        return Point(-1, 0);
    case 'R':
        return Point(1, 0);
    case 'E':
        return Point(1, -1);
    case 'F':
        return Point(1, 1);
    case 'G':
        return Point(-1, 1);
    case 'H':
        return Point(-1, -1);
    default:
        return std::nullopt;
    }
}

void plot(Surface &out, Point at, uint8_t color) {
    if (at.x >= 0 && at.y >= 0 && at.x < out.w && at.y < out.h)
        *draw::at(out, at.x, at.y) = color;
}

// The glyphs that are in the programs rather than the file (0986:3865 in paga1.002, 0000:4a52 in paga1.001, 0cee:53e9 in
// paga2.002, 0bc7:4e41 in paga3.002). Each has those its messages use, alike in all of them.
const std::string &signGlyph(char character) {
    static const std::array<std::pair<char, std::string>, 14> kSigns{{
        {' ', "BR8"},
        {'!', "BRR0BU2NU4ENU2BD3BR3"},
        {'$', "BUR2NDREHL2HERNUR2BD5BR2"},
        {',', "BRNUNGBR2"},
        {'-', "BU3R4BD3BR2"},
        {'.', "BRR0BR2"},
        {':', "BER0BU3R0BR2BD4"},
        {'\'', "BU4UBR2DBD4BR2"}, // a double quotation mark
        {'?', "BU4RUR2FDGLBD2R0BR4"},
        {'`', "BU4EUBR4BD6"}, // an apostrophe
        {'/', "E5BD5BR2"},
        {'@', "BU2U2E2R2F2D2G2L2H2BR2NR2U2R2BR3BD4"}, // a copyright sign
        {'t', "BU5R2LND2RBR2ND2F2E2D2BD3BR3"},        // a trade mark's "TM"
        {0, ""},
    }};
    const auto sign = std::ranges::find_if(kSigns, [&](const auto &s) { return s.first == character; });
    return sign == kSigns.end() ? kSigns.back().second : sign->second;
}

} // namespace

// The next row or column from a quarter of the way there, by 1068:3d07 in paga1.002.
void drawLine(Surface &out, Point from, Point to, uint8_t color) {
    if (from.x > to.x)
        std::swap(from, to);
    const int dx = to.x - from.x;
    const int dy = std::abs(to.y - from.y);
    const int down = to.y < from.y ? -1 : 1;
    const int64_t longer = std::max({dx, dy, 1});
    const int64_t shorter = std::min(dx, dy);
    for (int i = 0; i <= std::max(dx, dy); ++i) {
        const int across = int((4 * i * shorter + 3 * longer) / (4 * longer));
        plot(out, dx > dy ? Point(from.x + i, from.y + down * across) : Point(from.x + across, from.y + down * i),
             color);
    }
}

Error drawString(Surface &out, std::string_view commands, Point &pen, uint8_t &color) {
    Commands scan(commands);
    bool draws = true;    // not after a B
    bool returns = false; // after an N
    while (const char command = scan.take()) {
        const auto bad = [&] { return Error::fail(std::string("DRAW can't make out its \"") + command + "\""); };
        if (command == 'B') {
            draws = false;
            continue;
        }
        if (command == 'N') {
            returns = true;
            continue;
        }
        if (command == 'C') {
            const std::optional<int> given = scan.number();
            if (!given || *given > 15)
                return bad();
            color = uint8_t(*given);
            continue;
        }
        Point to = pen;
        if (command == 'M') {
            const char signX = scan.sign();
            const std::optional<int> x = scan.number();
            if (!x || scan.take() != ',')
                return bad();
            const char signY = scan.sign();
            const std::optional<int> y = scan.number();
            if (!y)
                return bad();
            // A sign before the first makes both a way to go rather than a place.
            const int wayX = signX == '-' ? -*x : *x;
            const int wayY = signY == '-' ? -*y : *y;
            to = signX ? Point(pen.x + wayX, pen.y + wayY) : Point(wayX, wayY);
        } else if (const std::optional<Point> way = direction(command)) {
            const int far = scan.number().value_or(1);
            to = {pen.x + way->x * far, pen.y + way->y * far};
        } else {
            return bad();
        }
        if (std::abs(to.x) > kFarthest || std::abs(to.y) > kFarthest)
            return bad();
        if (draws)
            drawLine(out, pen, to, color);
        if (!returns)
            pen = to;
        draws = true;
        returns = false;
    }
    return Error::success();
}

Error Font::read(std::span<const uint8_t> file) {
    std::string_view rest(reinterpret_cast<const char *>(file.data()), file.size());
    std::array<std::string, kGlyphs * 2> strings;
    Surface board;
    draw::create(board, 1, 1);
    for (size_t i = 0; i < strings.size(); ++i) {
        const std::string_view line = rest.substr(0, rest.find('\n'));
        rest.remove_prefix(std::min(line.size() + 1, rest.size()));
        const size_t open = line.find('"');
        const size_t close = line.rfind('"');
        const std::string name = "glyph " + std::to_string(i + 1);
        if (open == std::string_view::npos || close <= open + 1)
            return Error::fail(name + " is missing");
        strings.at(i) = line.substr(open + 1, close - open - 1);
        Point pen;
        uint8_t color = 0;
        if (Error err = drawString(board, strings.at(i), pen, color))
            return Error::fail(name + ": " + err.message);
    }
    _strings = std::move(strings);
    return Error::success();
}

const std::string &Font::glyph(char character) const {
    if (character >= 'A' && character <= 'Z')
        return _strings.at(size_t(character - 'A'));
    if (character >= '0' && character <= '9')
        return _strings.at(kLetters + size_t(character - '0'));
    return signGlyph(character);
}

const std::string &Font::outlineGlyph(char character) const {
    if (character >= 'A' && character <= 'Z')
        return _strings.at(kGlyphs + size_t(character - 'A'));
    if (character >= '0' && character <= '9')
        return _strings.at(kGlyphs + kLetters + size_t(character - '0'));
    return signGlyph(0);
}

void Font::write(Surface &out, std::string_view text, Point &pen, uint8_t color) const {
    for (const char character : text)
        drawString(out, glyph(character), pen, color);
}

void Font::outline(Surface &out, std::string_view text, Point pen, uint8_t color) const {
    constexpr std::array<Point, 4> kRound{{{0, -1}, {-1, 0}, {1, 0}, {0, 1}}};
    for (const char character : text) {
        const std::string &commands = glyph(character);
        const std::string &own = outlineGlyph(character);
        if (!own.empty()) {
            Point from = pen;
            drawString(out, own, from, color);
        } else {
            // The signs' outlines are the program's: just the pixels next to the sign's.
            for (const Point by : kRound) {
                Point from(pen.x + by.x, pen.y + by.y);
                drawString(out, commands, from, color);
            }
        }
        Surface nowhere;
        draw::create(nowhere, 1, 1);
        drawString(nowhere, commands, pen, color);
    }
}

Surface drawMessage(const Font &font, std::span<const MessageLine> lines, Display display) {
    Surface screen;
    draw::create(screen, 320, 200);
    for (const MessageLine &line : lines) {
        Point pen(line.x, line.y);
        font.write(screen, line.text, pen, uint8_t(display == Display::kEga ? line.egaColor : line.cgaColor));
    }
    return screen;
}

} // namespace reluva::paganitzu
