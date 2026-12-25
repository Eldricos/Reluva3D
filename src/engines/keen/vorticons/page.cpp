// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/page.h"

#include <algorithm>

namespace reluva::keen::vorticons {

void Page::draw(const Picture &picture, int x, int y) {
    const int left = x + kMargin;
    const int top = y + kMargin;
    const int first = std::max(0, -left);
    const int last = std::min(picture.width, kWidth - left);
    for (int row = std::max(0, -top); row < std::min(picture.height, kHeight - top); ++row) {
        uint8_t *to = &_pixels[size_t(top + row) * kWidth];
        for (int column = first; column < last; ++column) {
            const uint8_t from = picture.at(column, row);
            uint8_t &pixel = to[left + column];
            pixel = from & kClear ? uint8_t(pixel | (from & 15)) : from;
        }
    }
}

void Page::drawMasked(const Picture &picture, const Picture &mask, int x, int y) {
    const int left = x + kMargin;
    const int top = y + kMargin;
    for (int row = std::max(0, -top); row < std::min(picture.height, kHeight - top); ++row) {
        for (int column = std::max(0, -left); column < std::min(picture.width, kWidth - left); ++column) {
            uint8_t &pixel = _pixels[size_t(top + row) * kWidth + size_t(left + column)];
            const uint8_t kept = mask.at(column, row);
            pixel = uint8_t((pixel & kept) | (picture.at(column, row) & ~kept));
        }
    }
}

void Page::drawAt(const Picture &picture, int column, int y) {
    draw(picture, column * 8 - kMargin, _panY + y);
}

void Page::scroll(int top, int bottom, int rows) {
    const auto row = [this](int y) { return _pixels.begin() + ptrdiff_t(kMargin + _panY + y) * kWidth; };
    if (rows < 0)
        std::copy(row(top - rows), row(bottom), row(top));
    else
        std::copy_backward(row(top), row(bottom - rows), row(bottom));
}

void Page::setPan(int x, int y) {
    _panX = x;
    _panY = y;
}

const uint8_t *Page::shownRow(int y) const {
    return &_pixels[size_t(kMargin + _panY + y) * kWidth + size_t(kMargin + _panX)];
}

} // namespace reluva::keen::vorticons
