// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/formats/pictures.h"

#include "common/bytes.h"
#include "graphics/cga.h"

#include <algorithm>
#include <string>

namespace reluva::wof {

namespace {

Error cutShort(size_t has, size_t of) {
    return Error::fail("Cut short: it has " + std::to_string(has) + " of its " + std::to_string(of) + " pictures");
}

} // namespace

Error readPictures(std::span<const uint8_t> file, int count, int width, int height, std::vector<Surface> &out) {
    constexpr size_t kHeader = 4;
    const size_t used = kHeader + cga::rowBytes(width) * size_t(height);
    const size_t size = used + used % 2; // a wedge's 379 bytes are followed by a spare one
    std::vector<Surface> pictures(size_t(std::max(count, 0)));
    for (size_t i = 0; i < pictures.size(); ++i) {
        if (file.size() < size * (i + 1))
            return cutShort(file.size() / size, pictures.size());
        const std::span<const uint8_t> record = file.subspan(size * i, size);
        // The width is in bits, two to a pixel.
        if (readLE16(record.data()) != width * 2 || readLE16(&record[2]) != height ||
            !cga::unpack(record.subspan(kHeader), width, height, pictures[i]))
            return Error::fail("Picture " + std::to_string(i) + " isn't " + std::to_string(width) + "x" +
                               std::to_string(height));
    }
    out = std::move(pictures);
    return Error::success();
}

Error readHostess(std::span<const uint8_t> file, std::span<const HostessShape> shapes,
                  std::vector<HostessPicture> &out) {
    std::vector<HostessPicture> pictures;
    for (const HostessShape &shape : shapes) {
        const size_t size = cga::rowBytes(shape.width) * size_t(shape.height);
        // Each picture's mask follows it, so there's as much again before this one.
        const size_t at = shape.offset * 2;
        HostessPicture hostess;
        if (at + size * 2 > file.size() ||
            !cga::unpack(file.subspan(at, size), shape.width, shape.height, hostess.picture) ||
            !cga::unpack(file.subspan(at + size, size), shape.width, shape.height, hostess.mask))
            return cutShort(pictures.size(), shapes.size());
        pictures.push_back(std::move(hostess));
    }
    out = std::move(pictures);
    return Error::success();
}

void drawHostess(Surface &screen, int x, int y, const HostessPicture &hostess) {
    const Surface &picture = hostess.picture;
    if (screen.format != PixelFormat::kCLUT8)
        return;
    for (int row = std::max(0, -y); row < std::min(picture.h, screen.h - y); ++row) {
        uint8_t *to = screen.row(y + row);
        for (int column = std::max(0, -x); column < std::min(picture.w, screen.w - x); ++column)
            to[x + column] = uint8_t((to[x + column] & hostess.mask.row(row)[column]) | picture.row(row)[column]);
    }
}

} // namespace reluva::wof
