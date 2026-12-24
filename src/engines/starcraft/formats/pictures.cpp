// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starcraft/formats/pictures.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::starcraft {

image::Image colour(const IndexedImage &picture, const Palette &palette, bool transparent) {
    image::Image out;
    out.w = picture.w;
    out.h = picture.h;
    out.rgba.reserve(picture.pixels.size() * 4);
    for (const uint8_t index : picture.pixels) {
        const uint8_t *rgb = &palette[size_t{index} * 3];
        out.rgba.insert(out.rgba.end(), {rgb[0], rgb[1], rgb[2], uint8_t(transparent && index == 0 ? 0 : 255)});
    }
    return out;
}

Error readPcx(std::span<const uint8_t> data, IndexedImage &picture, Palette &palette) {
    constexpr size_t kHeader = 128;
    constexpr size_t kPaletteSize = 769; // with the 12 before it
    if (data.size() < kHeader + kPaletteSize || data[0] != 10 || data[2] != 1)
        return Error::fail("it isn't a PCX picture");
    if (data[3] != 8 || data[65] != 1 || data[data.size() - kPaletteSize] != 12)
        return Error::fail("it isn't a PCX picture of 256 colours");
    const int width = readLE16(&data[8]) - readLE16(&data[4]) + 1;
    const int height = readLE16(&data[10]) - readLE16(&data[6]) + 1;
    const int rowBytes = readLE16(&data[66]);
    if (width <= 0 || height <= 0 || rowBytes < width)
        return Error::fail("its header is damaged");
    std::ranges::copy(data.last(kPaletteSize - 1), palette.begin());

    const std::span<const uint8_t> packed = data.subspan(kHeader, data.size() - kHeader - kPaletteSize);
    picture = {width, height, {}};
    std::vector<uint8_t> row;
    size_t at = 0;
    for (int y = 0; y < height; ++y) {
        row.clear();
        while (row.size() < size_t(rowBytes)) {
            if (at >= packed.size())
                return Error::fail("it's cut short");
            uint8_t value = packed[at++];
            size_t count = 1;
            if (value >= 0xc0) {
                count = value & 0x3f;
                if (at >= packed.size())
                    return Error::fail("it's cut short");
                value = packed[at++];
            }
            row.insert(row.end(), count, value);
        }
        picture.pixels.insert(picture.pixels.end(), row.begin(), row.begin() + width);
    }
    return Error::success();
}

Error readWpe(std::span<const uint8_t> data, Palette &palette) {
    if (data.size() != 1024)
        return Error::fail("it isn't a palette of 256 colours");
    for (size_t i = 0; i < 256; ++i)
        std::ranges::copy(data.subspan(i * 4, 3), &palette[i * 3]);
    return Error::success();
}

namespace {

/** One row of a packed frame, `out.size()` pixels; false if it runs past the row or the file. */
bool unpackRow(std::span<const uint8_t> data, size_t at, std::span<uint8_t> out) {
    for (size_t x = 0; x < out.size();) {
        if (at >= data.size())
            return false;
        const uint8_t code = data[at++];
        const size_t count = code & 0x80 ? code & 0x7f : code & 0x40 ? code & 0x3f : code;
        if (count > out.size() - x)
            return false;
        const std::span<uint8_t> run = out.subspan(x, count);
        x += count;
        if (code & 0x80)
            continue;
        const size_t bytes = code & 0x40 ? 1 : count;
        if (bytes > data.size() - at)
            return false;
        if (code & 0x40)
            std::ranges::fill(run, data[at]);
        else
            std::ranges::copy(data.subspan(at, count), run.begin());
        at += bytes;
    }
    return true;
}

} // namespace

Error Grp::open(std::span<const uint8_t> data) {
    *this = {};
    constexpr size_t kHeader = 6;
    constexpr size_t kRecord = 8;
    if (data.size() < kHeader)
        return Error::fail("it's cut short");
    const size_t count = readLE16(&data[0]);
    _width = readLE16(&data[2]);
    _height = readLE16(&data[4]);
    if (data.size() < kHeader + count * kRecord)
        return Error::fail("it's cut short");
    struct Place {
        int x;
        int y;
        int w;
        int h;
        size_t at;
    };
    std::vector<Place> places;
    size_t end = 0;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *record = &data[kHeader + i * kRecord];
        const Place place = {record[0], record[1], record[2], record[3], readLE32(record + 4)};
        if (place.x + place.w > _width || place.y + place.h > _height)
            return Error::fail("a frame is outside its canvas");
        end = std::max(end, place.at + size_t(place.w) * size_t(place.h));
        places.push_back(place);
    }
    // Nothing in the file says that its frames aren't packed, but then the last one ends where the file does.
    const bool stored = end == data.size();
    for (const Place &place : places) {
        Frame frame = {place.x, place.y, {place.w, place.h, std::vector<uint8_t>(size_t(place.w) * size_t(place.h))}};
        const size_t width = size_t(place.w);
        for (size_t y = 0; y < size_t(place.h); ++y) {
            const std::span<uint8_t> row = std::span(frame.picture.pixels).subspan(y * width, width);
            if (stored) {
                std::ranges::copy(data.subspan(place.at + y * width, width), row.begin());
                continue;
            }
            const size_t offset = place.at + y * 2;
            if (offset + 2 > data.size() || !unpackRow(data, place.at + readLE16(&data[offset]), row))
                return Error::fail("a frame is damaged");
        }
        _frames.push_back(std::move(frame));
    }
    return Error::success();
}

IndexedImage Grp::frame(size_t index) const {
    const Frame &frame = _frames[index];
    IndexedImage out = {_width, _height, std::vector<uint8_t>(size_t(_width) * size_t(_height))};
    for (int y = 0; y < frame.picture.h; ++y)
        std::copy_n(frame.picture.pixels.begin() + long(y) * frame.picture.w, frame.picture.w,
                    out.pixels.begin() + long(frame.y + y) * _width + frame.x);
    return out;
}

} // namespace reluva::starcraft
