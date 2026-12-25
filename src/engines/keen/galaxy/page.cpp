// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/page.h"

#include <algorithm>

namespace reluva::keen::galaxy {

void Page::draw(const Picture &picture, int x, int y) {
    const int first = std::max(0, -x);
    const int last = std::min(picture.width, kWidth - x);
    for (int row = std::max(0, -y); row < std::min(picture.height, kHeight - y); ++row) {
        uint8_t *to = &_pixels[size_t(y + row) * kWidth];
        for (int column = first; column < last; ++column) {
            const uint8_t from = picture.at(column, row);
            uint8_t &pixel = to[x + column];
            pixel = from & kClear ? uint8_t(pixel | (from & 15)) : from;
        }
    }
}

void Page::fill(int x, int y, int width, int height, uint8_t color) {
    const int left = std::max(x, 0);
    const int right = std::min(x + width, kWidth);
    for (int row = std::max(y, 0); row < std::min(y + height, kHeight) && left < right; ++row)
        std::fill_n(&_pixels[size_t(row) * kWidth + size_t(left)], right - left, color);
}

void Page::set(int x, int y, uint8_t color) {
    if (x >= 0 && x < kWidth && y >= 0 && y < kHeight)
        _pixels[size_t(y) * kWidth + size_t(x)] = color;
}

void Page::flip(int x, int y, uint8_t color) {
    if (x >= 0 && x < kWidth && y >= 0 && y < kHeight)
        _pixels[size_t(y) * kWidth + size_t(x)] ^= color;
}

void Page::copy(const Page &from, int x, int y, int width, int height, int toY) {
    const int left = std::max(x, 0);
    const int right = std::min(x + width, kWidth);
    for (int row = 0; row < height && left < right; ++row)
        if (y + row >= 0 && y + row < kHeight && toY + row >= 0 && toY + row < kHeight)
            std::copy_n(&from._pixels[size_t(y + row) * kWidth + size_t(left)], right - left,
                        &_pixels[size_t(toY + row) * kWidth + size_t(left)]);
}

void Page::setPan(int x, int y) {
    _panX = x;
    _panY = y;
}

const uint8_t *Page::shownRow(int y) const {
    return &_pixels[size_t(_panY + y) * kWidth + size_t(_panX)];
}

} // namespace reluva::keen::galaxy
