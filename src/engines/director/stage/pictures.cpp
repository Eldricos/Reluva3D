// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/stage/pictures.h"

#include "engines/director/formats/bitmap.h"

#include <utility>

namespace reluva::director {

namespace {

constexpr size_t kMostBytes = size_t(128) << 20;

bool isWhite(const uint8_t *pixel) {
    return pixel[0] == 255 && pixel[1] == 255 && pixel[2] == 255;
}

} // namespace

const std::vector<uint8_t> &Picture::outside() const {
    if (!_outside.empty() || pixels.pixels.empty())
        return _outside;
    _outside.assign(size_t(pixels.w) * size_t(pixels.h), 0);
    std::vector<std::pair<int, int>> next;
    const auto reach = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= pixels.w || y >= pixels.h)
            return;
        uint8_t &mark = _outside[size_t(y) * size_t(pixels.w) + size_t(x)];
        if (mark || !isWhite(pixels.row(y) + ptrdiff_t(x) * 4))
            return;
        mark = 1;
        next.emplace_back(x, y);
    };
    for (int x = 0; x < pixels.w; ++x) {
        reach(x, 0);
        reach(x, pixels.h - 1);
    }
    for (int y = 0; y < pixels.h; ++y) {
        reach(0, y);
        reach(pixels.w - 1, y);
    }
    while (!next.empty()) {
        const auto [x, y] = next.back();
        next.pop_back();
        reach(x - 1, y);
        reach(x + 1, y);
        reach(x, y - 1);
        reach(x, y + 1);
    }
    return _outside;
}

const Picture &Pictures::get(const Movie::Found &bitmap) {
    if (const auto given = _given.find(bitmap.member); given != _given.end())
        return given->second;
    const auto [entry, isNew] = _pictures.try_emplace(bitmap.member);
    Picture &picture = entry->second;
    if (!isNew)
        return picture;
    Bitmap read;
    if (Error err = readBitmap(bitmap.member->details, bitmap.cast->media(*bitmap.member, "BITD"), read))
        picture.problem = err.message;
    else if (!toFullColor(read, picture.pixels))
        picture.problem = "has a palette that isn't known";
    picture.registrationX = read.registrationX;
    picture.registrationY = read.registrationY;
    _bytes += picture.pixels.pixels.size();
    return picture;
}

void Pictures::set(const Movie::Found &bitmap, const Surface &pixels) {
    // The registration point stays the member's own.
    Picture picture;
    picture.registrationX = get(bitmap).registrationX;
    picture.registrationY = get(bitmap).registrationY;
    picture.pixels = pixels;
    _given.insert_or_assign(bitmap.member, std::move(picture));
}

void Pictures::trim() {
    if (_bytes <= kMostBytes)
        return;
    _pictures.clear();
    _bytes = 0;
}

} // namespace reluva::director
