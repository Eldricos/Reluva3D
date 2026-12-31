// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/interface/painter.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <utility>

namespace reluva::tgb {

namespace {

constexpr int kOne = 256; // a whole pixel, in the parts of one that pictures are stretched by

// A share of a colour: both 0-255, as the graphics card rounds it.
uint8_t share(uint32_t value, uint32_t of) {
    const uint32_t product = value * of + 128;
    return uint8_t((product + (product >> 8)) >> 8);
}

void put(uint8_t *pixel, Colour colour) {
    if (!colour.a)
        return;
    if (colour.a == 255) {
        std::memcpy(pixel, &colour, 4);
        return;
    }
    const uint8_t rest = 255 - colour.a;
    pixel[0] = uint8_t(share(colour.r, colour.a) + share(pixel[0], rest));
    pixel[1] = uint8_t(share(colour.g, colour.a) + share(pixel[1], rest));
    pixel[2] = uint8_t(share(colour.b, colour.a) + share(pixel[2], rest));
    pixel[3] = 255;
}

// Where each pixel of a stretched row or column comes from: two pixels of the
// picture, and how much of the second.
struct Source {
    int first;
    int second;
    int weight;
};

std::vector<Source> stretch(int from, int length, int size, int start, int end) {
    std::vector<Source> sources;
    for (int n = start; n < end; n++) {
        const int64_t middle = (int64_t(2 * n + 1) * length * kOne) / (2 * int64_t(size)) - kOne / 2;
        const int at = from + int(middle >> 8);
        const int last = from + length - 1;
        sources.push_back({std::clamp(at, from, last), std::clamp(at + 1, from, last), int(middle & (kOne - 1))});
    }
    return sources;
}

Colour mix(const image::Image &picture, const Source &x, const Source &y) {
    const uint8_t *const corners[4] = {picture.pixel(x.first, y.first), picture.pixel(x.second, y.first),
                                       picture.pixel(x.first, y.second), picture.pixel(x.second, y.second)};
    uint8_t mixed[4];
    for (int channel = 0; channel < 4; channel++) {
        const int above = corners[0][channel] * (kOne - x.weight) + corners[1][channel] * x.weight;
        const int below = corners[2][channel] * (kOne - x.weight) + corners[3][channel] * x.weight;
        mixed[channel] = uint8_t((above * (kOne - y.weight) + below * y.weight + kOne * kOne / 2) / (kOne * kOne));
    }
    return {mixed[0], mixed[1], mixed[2], mixed[3]};
}

// Four colours that lie together in a picture, mixed by how far a place is
// from each. Two channels are worked on at once, 32 bits for each.
class Mixer {
public:
    Mixer(const image::Image &picture, const Rect &part) : _picture(picture), _part(part) {}

    // A place from the part's first corner, in 65536ths of a pixel.
    Colour at(int64_t x, int64_t y) const {
        // The middle of a pixel is where it's all that pixel's colour.
        x -= kUnit / 2;
        y -= kUnit / 2;
        const int left = int(x >> 16);
        const int top = int(y >> 16);
        const auto across = uint64_t((x >> 8) & 255);
        const auto down = uint64_t((y >> 8) & 255);
        const uint8_t *const above = _picture.pixel(0, row(top));
        const uint8_t *const below = _picture.pixel(0, row(top + 1));
        const ptrdiff_t first = ptrdiff_t(column(left)) * 4;
        const ptrdiff_t second = ptrdiff_t(column(left + 1)) * 4;
        const uint32_t corners[4] = {read(above + first), read(above + second), read(below + first),
                                     read(below + second)};
        // Most of an item's picture is clear.
        if (!((corners[0] | corners[1] | corners[2] | corners[3]) & kOpaque))
            return {0, 0, 0, 0};
        if (corners[0] == corners[1] && corners[0] == corners[2] && corners[0] == corners[3])
            return colour(corners[0]);
        const uint64_t weights[4] = {(256 - across) * (256 - down), across * (256 - down), (256 - across) * down,
                                     across * down};
        uint64_t even = kHalves;
        uint64_t odd = kHalves;
        for (int n = 0; n < 4; n++) {
            even += spread(corners[n]) * weights[n];
            odd += spread(corners[n] >> 8) * weights[n];
        }
        return colour(gather(even) | (gather(odd) << 8));
    }

    static constexpr int64_t kUnit = 65536;

private:
    static constexpr uint64_t kHalves = 0x0000800000008000;

    // The bits of a pixel's opacity, its last byte.
    static constexpr uint32_t kOpaque = std::endian::native == std::endian::little ? 0xff000000 : 0xff;

    static uint32_t read(const uint8_t *pixel) {
        uint32_t value;
        std::memcpy(&value, pixel, 4);
        return value;
    }
    static Colour colour(uint32_t value) {
        std::array<uint8_t, 4> parts;
        std::memcpy(parts.data(), &value, 4);
        return {parts[0], parts[1], parts[2], parts[3]};
    }
    static uint64_t spread(uint32_t value) { return (value & 0xff) | (uint64_t(value & 0xff0000) << 16); }
    static uint32_t gather(uint64_t sums) { return uint32_t((sums >> 16) & 0xff) | uint32_t((sums >> 32) & 0xff0000); }
    int column(int x) const { return _part.left + std::clamp(x, 0, _part.width() - 1); }
    int row(int y) const { return _part.top + std::clamp(y, 0, _part.height() - 1); }

    const image::Image &_picture;
    Rect _part;
};

// The same for a whole row of a picture that isn't turned: the two rows it's
// between are mixed first, for all of its columns, which compilers do many at
// a time. The mixing itself is the same, to the last bit.
class RowMixer {
public:
    RowMixer(const image::Image &picture, const Rect &part)
        : _picture(picture), _part(part), _row(size_t(part.width()) * 4) {}

    // Where a column of the screen comes from, by its place in the picture, in 65536ths of a pixel.
    void addColumn(int64_t x) {
        x -= Mixer::kUnit / 2;
        const int left = int(x >> 16);
        const auto within = [this](int column) { return uint32_t(std::clamp(column, 0, _part.width() - 1)); };
        _columns.push_back({within(left), within(left + 1), uint32_t((x >> 8) & 255)});
    }

    void setRow(int64_t y) {
        y -= Mixer::kUnit / 2;
        const int top = int(y >> 16);
        const auto row = [this](int at) {
            return _picture.pixel(_part.left, _part.top + std::clamp(at, 0, _part.height() - 1));
        };
        const uint8_t *const above = row(top);
        const uint8_t *const below = row(top + 1);
        const auto down = uint16_t((y >> 8) & 255);
        const auto up = uint16_t(256 - down);
        uint16_t *const mixed = _row.data();
        const size_t count = _row.size();
        for (size_t n = 0; n < count; n++)
            mixed[n] = uint16_t(above[n] * up + below[n] * down);
    }

    Colour at(size_t n) const {
        const Column &column = _columns[n];
        const uint16_t *const first = _row.data() + size_t(column.first) * 4;
        const uint16_t *const second = _row.data() + size_t(column.second) * 4;
        // Most of an item's picture is clear.
        if (!(first[3] | second[3]))
            return {0, 0, 0, 0};
        const uint32_t across = column.across;
        const auto mixed = [&](int part) {
            return uint8_t((first[part] * (256 - across) + second[part] * across + 32768) >> 16);
        };
        return {mixed(0), mixed(1), mixed(2), mixed(3)};
    }

private:
    struct Column {
        uint32_t first;
        uint32_t second;
        uint32_t across; // how much of the second, in 256ths
    };

    const image::Image &_picture;
    Rect _part;
    std::vector<Column> _columns;
    std::vector<uint16_t> _row; // the row, in 256ths of a level
};

// Graphics cards put corners on a grid of 256ths of a pixel, which decides
// whether a side takes in the pixels whose middle it all but goes through.
Quad onGrid(const Quad &quad) {
    const auto round = [](float value) { return std::floor(value * kOne + 0.5f) / kOne; };
    const float x = round(quad.x);
    const float y = round(quad.y);
    return {x,
            y,
            round(quad.x + quad.acrossX) - x,
            round(quad.y + quad.acrossY) - y,
            round(quad.x + quad.downX) - x,
            round(quad.y + quad.downY) - y};
}

bool isBreak(const uint8_t *pixel, const uint8_t *line) {
    return std::memcmp(pixel, line, 4) == 0;
}

} // namespace

void Painter::setClip(const Rect &clip) {
    _clip = clip;
    _clip.clip(Rect(0, 0, _surface.w, _surface.h));
}

void Painter::blend(int x, int y, Colour colour) {
    put(_surface.row(y) + ptrdiff_t(x) * 4, colour);
}

void Painter::fill(const Rect &area, Colour colour) {
    Rect inside = area;
    inside.clip(_clip);
    for (int y = inside.top; y < inside.bottom; y++)
        for (int x = inside.left; x < inside.right; x++)
            blend(x, y, colour);
}

void Painter::frame(const Rect &area, Colour colour) {
    fill(Rect(area.left, area.top, area.right, area.top + 1), colour);
    fill(Rect(area.left, area.bottom - 1, area.right, area.bottom), colour);
    fill(Rect(area.left, area.top + 1, area.left + 1, area.bottom - 1), colour);
    fill(Rect(area.right - 1, area.top + 1, area.right, area.bottom - 1), colour);
}

void Painter::picture(const image::Image &picture, const Rect &part, const Rect &area, uint8_t opacity) {
    Rect source = part;
    source.clip(Rect(0, 0, picture.w, picture.h));
    Rect inside = area;
    inside.clip(_clip);
    if (source.isEmpty() || inside.isEmpty())
        return;
    const std::vector<Source> across =
        stretch(source.left, source.width(), area.width(), inside.left - area.left, inside.right - area.left);
    const std::vector<Source> down =
        stretch(source.top, source.height(), area.height(), inside.top - area.top, inside.bottom - area.top);
    const bool isPlain = source.width() == area.width() && source.height() == area.height();
    for (int y = inside.top; y < inside.bottom; y++) {
        const Source &row = down[size_t(y - inside.top)];
        uint8_t *to = _surface.row(y) + ptrdiff_t(inside.left) * 4;
        for (const Source &column : across) {
            Colour colour;
            if (isPlain) {
                const uint8_t *const from = picture.pixel(column.first, row.first);
                colour = {from[0], from[1], from[2], from[3]};
            } else {
                colour = mix(picture, column, row);
            }
            if (opacity != 255)
                colour.a = share(colour.a, opacity);
            put(to, colour);
            to += 4;
        }
    }
}

void Painter::quad(const image::Image &picture, const Rect &part, const Quad &where, Colour tint) {
    const Quad to = onGrid(where);
    Rect source = part;
    source.clip(Rect(0, 0, picture.w, picture.h));
    const double turn = double(to.acrossX) * double(to.downY) - double(to.acrossY) * double(to.downX);
    if (source.isEmpty() || turn == 0 || !std::isfinite(turn) || !tint.a)
        return;
    const auto bounds = [](float corner, float across, float down) {
        const float from = corner + std::min(across, 0.0f) + std::min(down, 0.0f);
        const float end = corner + std::max(across, 0.0f) + std::max(down, 0.0f);
        // Far more than any screen, and still a whole number.
        constexpr float kFar = 1e6f;
        return std::pair(int(std::floor(std::clamp(from, -kFar, kFar))), int(std::ceil(std::clamp(end, -kFar, kFar))));
    };
    const auto [left, right] = bounds(to.x, to.acrossX, to.downX);
    const auto [top, bottom] = bounds(to.y, to.acrossY, to.downY);
    Rect inside(left, top, right, bottom);
    inside.clip(_clip);

    // How far a pixel along or down the screen is in the picture.
    const double unit = double(Mixer::kUnit);
    const double width = source.width() * unit;
    const double height = source.height() * unit;
    const double columnX = double(to.downY) / turn * width;
    const double columnY = -double(to.acrossY) / turn * height;
    const double rowX = -double(to.downX) / turn * width;
    const double rowY = double(to.acrossX) / turn * height;
    const Mixer mixer(picture, source);
    const bool isTinted = tint != Colour{255, 255, 255, 255};
    // A side right through a row's middle leaves that row out if it's the
    // top one, and takes it in if it's the bottom one. So a pixel's middle is
    // looked for a little higher, by less than the corners' grid can tell.
    constexpr double kHigher = 1.0 / 4096;
    const auto isIn = [&](int x, int y) {
        const double across = x + 0.5 - double(to.x);
        const double down = y + 0.5 - kHigher - double(to.y);
        const double edgeX = across * columnX + down * rowX;
        const double edgeY = across * columnY + down * rowY;
        return edgeX >= 0 && edgeY >= 0 && edgeX < width && edgeY < height;
    };
    const auto paint = [&](uint8_t *pixel, Colour colour) {
        if (isTinted)
            colour = {share(colour.r, tint.r), share(colour.g, tint.g), share(colour.b, tint.b),
                      share(colour.a, tint.a)};
        put(pixel, colour);
    };
    const bool isTurned = columnY != 0 || rowX != 0;
    RowMixer rows(picture, source);
    if (!isTurned)
        for (int x = inside.left; x < inside.right; x++)
            rows.addColumn(int64_t((x + 0.5 - double(to.x)) * columnX));
    for (int y = inside.top; y < inside.bottom; y++) {
        // What a row of the screen has of it is all in one piece.
        int first = inside.left;
        int end = inside.right;
        while (first < end && !isIn(first, y))
            first++;
        while (first < end && !isIn(end - 1, y))
            end--;
        if (first == end)
            continue;
        const double down = y + 0.5 - double(to.y);
        uint8_t *pixel = _surface.row(y) + ptrdiff_t(first) * 4;
        if (!isTurned) {
            rows.setRow(int64_t(down * rowY));
            for (int x = first; x < end; x++, pixel += 4)
                if (const Colour colour = rows.at(size_t(x - inside.left)); colour.a)
                    paint(pixel, colour);
            continue;
        }
        for (int x = first; x < end; x++, pixel += 4) {
            const double across = x + 0.5 - double(to.x);
            const Colour colour =
                mixer.at(int64_t(across * columnX + down * rowX), int64_t(across * columnY + down * rowY));
            if (colour.a)
                paint(pixel, colour);
        }
    }
}

void Painter::tiles(const image::Image &picture, const Rect &area) {
    if (picture.w <= 0 || picture.h <= 0)
        return;
    const Rect before = _clip;
    Rect inside = area;
    inside.clip(_clip);
    _clip = inside;
    for (int y = area.top; y < inside.bottom; y += picture.h)
        for (int x = area.left; x < inside.right; x += picture.w)
            this->picture(picture, Rect(x, y, x + picture.w, y + picture.h));
    _clip = before;
}

int Painter::text(const Font &font, int x, int y, std::string_view text, Colour colour, const TextColours *colours) {
    Colour now = colour;
    for (const char character : text) {
        if (const int change = colourChange(character); change >= 0) {
            if (colours)
                now = size_t(change) < colours->size() ? (*colours)[size_t(change)] : colour;
            continue;
        }
        const Font::Letter *const letter = font.letter(uint8_t(character));
        if (!letter)
            continue;
        const image::Image &picture = font.pictures[size_t(letter->picture)];
        const int left = x + letter->across;
        const int top = y + font.foot - letter->up;
        Rect area(left, top, left + letter->width, top + letter->height);
        area.clip(_clip);
        for (int row = area.top; row < area.bottom; row++)
            for (int column = area.left; column < area.right; column++) {
                const uint8_t covered = picture.pixel(letter->x + column - left, letter->y + row - top)[0];
                blend(column, row, {now.r, now.g, now.b, share(covered, now.a)});
            }
        x += letter->advance;
    }
    return x;
}

int textWidth(const Font &font, std::string_view text) {
    int width = 0;
    for (const char character : text)
        if (colourChange(character) < 0)
            if (const Font::Letter *const letter = font.letter(uint8_t(character)))
                width += letter->advance;
    return width;
}

size_t charactersWithin(const Font &font, std::string_view text, int width) {
    int used = 0;
    for (size_t n = 0; n < text.size(); n++) {
        const Font::Letter *const letter = colourChange(text[n]) < 0 ? font.letter(uint8_t(text[n])) : nullptr;
        used += letter ? letter->advance : 0;
        if (used > width)
            return n;
    }
    return text.size();
}

int colourChange(char character) {
    // As `\c0` to `\c9` are compiled, with the tab, the new line and the
    // return left out from among them; 15 goes back to the first colour.
    constexpr std::string_view kChanges = "\x01\x02\x03\x04\x05\x06\x07\x0b\x0c\x0e\x0f";
    if (character <= 0 || character > 15)
        return -1;
    const size_t found = kChanges.find(character);
    return found == std::string_view::npos ? -1 : int(found);
}

std::vector<Rect> pictureParts(const image::Image &picture) {
    std::vector<Rect> parts;
    if (picture.w <= 0 || picture.h <= 0)
        return parts;
    const uint8_t *const line = picture.pixel(0, 0);
    int top = 0;
    while (top < picture.h) {
        // A row of parts goes from one line across the whole picture to the next.
        while (top < picture.h && isBreak(picture.pixel(0, top), line))
            top++;
        int bottom = top;
        while (bottom < picture.h && !isBreak(picture.pixel(0, bottom), line))
            bottom++;
        if (bottom == top)
            break;
        int left = 0;
        while (left < picture.w) {
            int right = left;
            while (right < picture.w && !isBreak(picture.pixel(right, top), line))
                right++;
            // One can end above the rest of its row.
            int foot = top;
            while (right > left && foot < bottom && !isBreak(picture.pixel(left, foot), line))
                foot++;
            if (right > left)
                parts.emplace_back(left, top, right, foot);
            left = right + 1;
        }
        top = bottom;
    }
    return parts;
}

} // namespace reluva::tgb
