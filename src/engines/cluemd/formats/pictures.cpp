// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/formats/pictures.h"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

namespace reluva::cluemd {

namespace {

constexpr int kPlanes = 4;

constexpr std::array<Color, 16> kEgaColours = {{{0, 0, 0},
                                                {0, 0, 170},
                                                {0, 170, 0},
                                                {0, 170, 170},
                                                {170, 0, 0},
                                                {170, 0, 170},
                                                {170, 85, 0},
                                                {170, 170, 170},
                                                {85, 85, 85},
                                                {85, 85, 255},
                                                {85, 255, 85},
                                                {85, 255, 255},
                                                {255, 85, 85},
                                                {255, 85, 255},
                                                {255, 255, 85},
                                                {255, 255, 255}}};

// CGA's palette 0 without its bright bit, by CGACLUE.EXE's INT 10h (0baf:01fa).
constexpr std::array<Color, 4> kCgaColours = {{{0, 0, 0}, {0, 170, 0}, {170, 0, 0}, {170, 85, 0}}};

// What an EGA figure's values 1 to 3 are for each suspect, and for the
// victim (ds:03f8, used at 0152:18d8).
constexpr uint8_t kFigureColours[][3] = {{6, 7, 14}, {1, 7, 9}, {2, 7, 10}, {8, 7, 6},  {4, 7, 12}, {3, 7, 11},
                                         {5, 7, 13}, {8, 7, 4}, {15, 7, 0}, {8, 15, 7}, {8, 7, 6}};

Error cutShort(size_t has, size_t needs) {
    return Error::fail(std::to_string(has) + " bytes, fewer than the " + std::to_string(needs) + " it needs");
}

// Ors one plane of a line into its pixels: the leftmost is the highest bit.
void addPlane(const uint8_t *bytes, int plane, int width, uint8_t *pixels) {
    for (int x = 0; x < width; ++x)
        pixels[x] |= uint8_t((bytes[x / 8] >> (7 - x % 8) & 1) << plane);
}

// A picture held plane by plane, each whole before the next.
Surface planarPicture(const uint8_t *bytes, int planes, int w, int h) {
    Surface s;
    s.create(w, h, PixelFormat::kCLUT8);
    for (int plane = 0; plane < planes; ++plane)
        for (int y = 0; y < h; ++y, bytes += w / 8)
            addPlane(bytes, plane, w, s.row(y));
    return s;
}

// A CGA picture: two bits a pixel, its lines in order.
Surface cgaPicture(const uint8_t *bytes, int w, int h) {
    Surface s;
    s.create(w, h, PixelFormat::kCLUT8);
    for (int y = 0; y < h; ++y, bytes += w / 4)
        for (int x = 0; x < w; ++x)
            s.row(y)[x] = bytes[x / 4] >> (6 - x % 4 * 2) & 3;
    return s;
}

// An EGA screen: each line's bytes run-length coded, and the change from the
// line before (0bf8:0a36).
Error readEgaScreen(const std::vector<uint8_t> &file, Surface &out) {
    out.create(kScreenW, kScreenH, PixelFormat::kCLUT8);
    std::array<uint8_t, size_t(kScreenW) / 8 * kPlanes> line = {};
    size_t at = 0;
    for (int y = 0; y < kScreenH; ++y) {
        for (size_t x = 0; x < line.size();) {
            const uint8_t code = at < file.size() ? file[at] : 0;
            const size_t count = code & 0x7f;
            const bool copy = code & 0x80;
            ++at;
            if (at + (copy ? count : 1) > file.size())
                return Error::fail("it ends at line " + std::to_string(y) + " of " + std::to_string(kScreenH));
            if (x + count > line.size())
                return Error::fail("line " + std::to_string(y) + " is damaged");
            for (size_t i = 0; i < count; ++i)
                line[x++] ^= file[copy ? at + i : at];
            at += copy ? count : 1;
        }
        for (int plane = 0; plane < kPlanes; ++plane)
            addPlane(&line[size_t(plane) * kScreenW / 8], plane, kScreenW, out.row(y));
    }
    return Error::success();
}

} // namespace

std::span<const Color> palette(Display display) {
    if (display == Display::kEga)
        return kEgaColours;
    return kCgaColours;
}

Error readScreen(const std::vector<uint8_t> &file, Display display, Surface &out) {
    if (display == Display::kEga)
        return readEgaScreen(file, out);
    constexpr size_t kSize = size_t(kScreenW) / 4 * kScreenH;
    if (file.size() < kSize)
        return cutShort(file.size(), kSize);
    out = cgaPicture(file.data(), kScreenW, kScreenH);
    return Error::success();
}

Error readCards(const std::vector<uint8_t> &file, Display display, std::vector<Surface> &out) {
    out.clear();
    const bool ega = display == Display::kEga;
    const size_t each = size_t(kCardW) * kCardH / (ega ? 2 : 4);
    if (file.size() < each * kCards)
        return cutShort(file.size(), each * kCards);
    for (size_t i = 0; i < size_t(kCards); ++i) {
        const uint8_t *card = &file[i * each];
        out.push_back(ega ? planarPicture(card, kPlanes, kCardW, kCardH) : cgaPicture(card, kCardW, kCardH));
    }
    return Error::success();
}

Error readFigures(const std::vector<uint8_t> &file, Display display, std::vector<Surface> &out) {
    out.clear();
    constexpr size_t kEach = size_t(kFigureSize) * kFigureSize / 4;
    if (file.size() < kEach * kFigures)
        return cutShort(file.size(), kEach * kFigures);
    for (size_t i = 0; i < size_t(kFigures); ++i) {
        const uint8_t *bytes = &file[i * kEach];
        Surface figure = display == Display::kCga ? cgaPicture(bytes, kFigureSize, kFigureSize)
                                                  : planarPicture(bytes, 2, kFigureSize, kFigureSize);
        for (uint8_t &pixel : figure.pixels) {
            if (pixel == 0)
                pixel = kSeeThrough;
            else if (display == Display::kEga)
                pixel = kFigureColours[i / kFiguresPerSuspect][pixel - 1];
        }
        out.push_back(std::move(figure));
    }
    return Error::success();
}

Error readFont(const std::vector<uint8_t> &file, std::vector<Surface> &out) {
    out.clear();
    // The game asks for 128 (0ca8:149b), but the file it comes with has one fewer.
    constexpr size_t kLetters = 127;
    if (file.size() < kLetters * kLetterSize)
        return cutShort(file.size(), kLetters * kLetterSize);
    for (size_t at = 0; at + kLetterSize <= file.size() && out.size() < 128; at += kLetterSize)
        out.push_back(planarPicture(&file[at], 1, kLetterSize, kLetterSize));
    return Error::success();
}

} // namespace reluva::cluemd
