// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/picture.h"

namespace reluva::keen {

Picture readPicture(std::span<const uint8_t> data, size_t stride, int widthBytes, int height, Mask mask) {
    if (widthBytes < 1 || height < 1)
        return {};
    const int planes = ega::kPlanes + (mask == Mask::kNone ? 0 : 1);
    Picture picture{widthBytes * 8, height, ega::readPlanes(data, stride, size_t(widthBytes) * size_t(height), planes)};
    if (picture.pixels.empty())
        return {};
    if (mask == Mask::kFirst)
        for (uint8_t &pixel : picture.pixels)
            pixel = uint8_t(pixel >> 1 | (pixel & 1 ? kClear : 0));
    return picture;
}

image::Image toImage(const Picture &picture) {
    image::Image image;
    image.w = picture.width;
    image.h = picture.height;
    image.rgba.reserve(picture.pixels.size() * 4);
    for (const uint8_t pixel : picture.pixels) {
        const Color color = ega::standardColors()[pixel % ega::kColors];
        image.rgba.insert(image.rgba.end(), {color.r, color.g, color.b, uint8_t(pixel & kClear ? 0 : 255)});
    }
    return image;
}

} // namespace reluva::keen
