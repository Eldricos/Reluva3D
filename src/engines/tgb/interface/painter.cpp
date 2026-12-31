// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/interface/painter.h"

#include <algorithm>
#include <cstddef>
#include <cstring>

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
