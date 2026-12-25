// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/text_crawl.h"

#include "engines/jedi/game/transition.h"

#include <algorithm>

namespace reluva::jedi {

namespace {

// All of it is worked out in 16.16 fixed point, products and quotients cut
// off, as at 0xd175c and 0xd192a.
constexpr int64_t kOne = 0x10000;
constexpr int64_t kHalf = kOne / 2;

int64_t times(int64_t a, int64_t b) {
    return (a * b) >> 16;
}

int64_t over(int64_t a, int64_t b) {
    return (a << 16) / b;
}

int64_t rounded(int64_t v) {
    return (v + kHalf) >> 16;
}

constexpr int kFirstRow = 30; // just under the horizon
constexpr int kLastRow = 198;
constexpr int kHorizon = 29;
constexpr int64_t kDepth = 12600 * kOne;
constexpr int64_t kTilt = 0xe666; // 0.9
// The text's edge from its middle, at a distance of 1. The original has 1010
// times 210, which 16.16 can't hold: this is what it leaves.
constexpr int64_t kEdge = (1010 * 210 - 3 * 0x10000) * kOne;
constexpr int64_t kStart = 0x1ae0000;

// From here on the text gets darker with the distance, one of its 32
// colours, the brightest last, for every ten.
constexpr int64_t kBright = 100 * kOne;
constexpr int64_t kDimming = 0x1999;
constexpr int64_t kDarkest = 0xe0;

} // namespace

TextCrawl::TextCrawl(const Delta &text)
    : _width(std::max(text.right - text.left + 1, 0)), _height(std::max(text.bottom - text.top + 1, 0)),
      _text(size_t(_width) * size_t(_height)) {
    text.draw(_text, _width, _height, {-text.left, -text.top, {}});
}

void TextCrawl::draw(std::vector<uint8_t> &screen, int y) const {
    const int64_t along = (int64_t(kScreenHeight - y) << 14) - kStart;
    for (int row = kFirstRow; row <= kLastRow; ++row) {
        const int64_t distance = over(kDepth / (row - kHorizon), kTilt);
        const int64_t source = rounded((int64_t(_height) << 16) - distance + along);
        if (source < 0 || source >= _height)
            continue;
        const int64_t right = over(kEdge, distance);
        const int64_t left = -right;
        const auto columns = int(rounded(right - left));
        const auto from = int(rounded(left)) + kScreenWidth / 2;
        const int64_t step = over(int64_t(_width - 1) << 16, right - left + kOne);
        const int64_t dim = distance > kBright ? rounded(times(distance - kBright, kDimming)) : 0;
        int64_t at = times((rounded(left) << 16) - left, step);
        const uint8_t *text = &_text[size_t(source) * size_t(_width)];
        for (int x = from; x < std::min(from + columns, kScreenWidth); ++x, at += step) {
            const int64_t column = rounded(at);
            if (x < 0 || column < 0 || column >= _width || !text[column])
                continue;
            screen[size_t(row) * kScreenWidth + size_t(x)] = uint8_t(std::max(text[column] - dim, kDarkest));
        }
    }
}

} // namespace reluva::jedi
