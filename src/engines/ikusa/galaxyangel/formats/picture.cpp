// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/formats/picture.h"

#include "common/bytes.h"
#include "common/code_page.h"

#include <algorithm>
#include <span>
#include <string_view>

namespace reluva::ikusa::galaxyangel {

namespace {

constexpr uint32_t kT32 = tagLE('T', '3', '2', ' ');
constexpr uint32_t kTbm = tagLE('T', 'B', 'M', ' ');
constexpr uint32_t k4444 = tagLE('4', '4', '4', '4');
constexpr uint32_t k1555 = tagLE('1', '5', '5', '5');
constexpr uint32_t kTan = tagLE('T', 'A', 'N', ' ');
constexpr uint32_t kPrm = tagLE('P', 'R', 'M', ' ');
constexpr uint32_t kRat = tagLE('R', 'A', 'T', ' ');

constexpr uint32_t kLargestSide = 4096; // the game's largest is 1,280
constexpr uint32_t kMostFrames = 1024;  // and its most, 10
constexpr size_t kObjectBytes = 56;
constexpr size_t kKeyBytes = 40;

Error cutShort() {
    return Error::fail("the picture is cut short");
}

std::string kindOf(uint32_t tag) {
    std::string kind;
    for (int shift = 0; shift < 32; shift += 8)
        if (const char letter = char(tag >> shift); letter != ' ')
            kind += letter;
    return kind;
}

// `bits` of a pixel from bit `at`, as 0 to 255.
uint8_t channel(uint32_t pixel, int at, int bits) {
    const uint32_t most = (1u << bits) - 1;
    return uint8_t((pixel >> at & most) * 255 / most);
}

void putPixel(uint32_t tag, int bits, const uint8_t *from, uint8_t *to) {
    to[3] = 255;
    if (bits >= 24) {
        to[0] = from[2];
        to[1] = from[1];
        to[2] = from[0];
        if (bits == 32)
            to[3] = from[3];
        return;
    }
    const uint32_t pixel = readLE16(from);
    if (tag == k4444) {
        to[0] = channel(pixel, 8, 4);
        to[1] = channel(pixel, 4, 4);
        to[2] = channel(pixel, 0, 4);
        to[3] = channel(pixel, 12, 4);
    } else if (tag == k1555) {
        to[0] = channel(pixel, 10, 5);
        to[1] = channel(pixel, 5, 5);
        to[2] = channel(pixel, 0, 5);
        to[3] = channel(pixel, 15, 1);
    } else {
        to[0] = channel(pixel, 11, 5);
        to[1] = channel(pixel, 5, 6);
        to[2] = channel(pixel, 0, 5);
    }
}

// A still picture: pieces of up to 256 by 256, as textures hold them.
Error readStill(std::span<const uint8_t> data, Picture &out) {
    if (data.size() < 32)
        return cutShort();
    const uint8_t *p = data.data();
    const uint32_t tag = readLE32(p);
    out.kind = kindOf(tag);
    out.flags = readLE32(p + 4);
    out.id = readLE32(p + 8);
    out.x = int(readLE32(p + 12));
    out.y = int(readLE32(p + 16));
    const uint32_t width = readLE32(p + 20);
    const uint32_t height = readLE32(p + 24);
    const uint32_t pieces = readLE32(p + 28);
    size_t offsets = 32;
    int bits = tag == kT32 ? 32 : 16;
    if (tag == kTbm) {
        if (data.size() < 40)
            return cutShort();
        bits = int(readLE32(p + 32));
        offsets = 40;
        if (bits != 16 && bits != 24)
            return Error::fail("the picture has " + std::to_string(bits) + " bits to a pixel");
    }
    if (width > kLargestSide || height > kLargestSide)
        return Error::fail("the picture is too large");
    if (pieces > (data.size() - offsets) / 4)
        return cutShort();
    out.width = int(width);
    out.height = int(height);
    image::Image image;
    image.w = out.width;
    image.h = out.height;
    image.rgba.assign(size_t(width) * height * 4, 0);
    for (uint32_t i = 0; i < pieces; ++i) {
        const size_t at = readLE32(p + offsets + i * 4);
        if (at > data.size() || data.size() - at < 16)
            return cutShort();
        const uint32_t x = readLE32(p + at);
        const uint32_t y = readLE32(p + at + 4);
        const uint32_t w = readLE32(p + at + 8);
        const uint32_t h = readLE32(p + at + 12);
        if (x > width || w > width - x || y > height || h > height - y)
            return Error::fail("a piece of the picture is outside it");
        const size_t pitch = (size_t(w) * size_t(bits) / 8 + 3) / 4 * 4;
        if (h && (data.size() - at - 16) / h < pitch)
            return cutShort();
        for (uint32_t row = 0; row < h; ++row)
            for (uint32_t column = 0; column < w; ++column)
                putPixel(tag, bits, p + at + 16 + row * pitch + column * size_t(bits) / 8,
                         image.pixel(int(x + column), int(y + row)));
    }
    out.frames.push_back(std::move(image));
    return Error::success();
}

// Frames, each a still picture of its own, and the steps that show them.
Error readFrames(std::span<const uint8_t> data, Picture &out) {
    if (data.size() < 44)
        return cutShort();
    const uint8_t *p = data.data();
    const uint32_t count = readLE32(p + 12);
    const size_t steps = readLE32(p + 40);
    if (count > kMostFrames || count > (data.size() - 44) / 4 || steps > data.size() || data.size() - steps < 8)
        return cutShort();
    Picture whole;
    whole.kind = kindOf(kTan);
    whole.flags = readLE32(p + 4);
    whole.id = readLE32(p + 20);
    whole.x = int(readLE32(p + 24));
    whole.y = int(readLE32(p + 28));
    whole.width = int(readLE32(p + 32));
    whole.height = int(readLE32(p + 36));
    const uint32_t stepCount = readLE32(p + steps);
    if (stepCount > (data.size() - steps - 8) / 8)
        return cutShort();
    for (uint32_t i = 0; i < stepCount; ++i) {
        const Picture::Step step = {readLE32(p + steps + 8 + i * 8), readLE32(p + steps + 12 + i * 8)};
        if (step.frame >= count)
            return Error::fail("the picture shows a frame it hasn't got");
        whole.steps.push_back(step);
    }
    for (uint32_t i = 0; i < count; ++i) {
        const size_t at = readLE32(p + 44 + i * 4);
        if (at > data.size())
            return cutShort();
        Picture frame;
        if (Error e = readStill(data.subspan(at), frame))
            return e;
        whole.frames.push_back(std::move(frame.frames.front()));
    }
    out = std::move(whole);
    return Error::success();
}

// A plain shape. All of the game's are one rectangle, as a strip of two triangles.
Error readShape(std::span<const uint8_t> data, Picture &out) {
    if (data.size() < 40)
        return cutShort();
    const uint8_t *p = data.data();
    out.kind = kindOf(kPrm);
    out.flags = readLE32(p + 4);
    out.id = readLE32(p + 8);
    const uint32_t colour = readLE32(p + 12);
    out.x = int(readLE32(p + 24));
    out.y = int(readLE32(p + 28));
    const uint32_t width = readLE32(p + 32);
    const uint32_t height = readLE32(p + 36);
    if (width > kLargestSide || height > kLargestSide)
        return Error::fail("the picture is too large");
    out.width = int(width);
    out.height = int(height);
    image::Image image;
    image.w = out.width;
    image.h = out.height;
    image.rgba.reserve(size_t(width) * height * 4);
    for (size_t i = 0; i < size_t(width) * height; ++i)
        for (const int shift : {16, 8, 0, 24})
            image.rgba.push_back(uint8_t(colour >> shift));
    out.frames.push_back(std::move(image));
    return Error::success();
}

} // namespace

bool isPicture(const std::vector<uint8_t> &data) {
    const uint32_t tag = data.size() < 4 ? 0 : readLE32(data.data());
    return tag == kT32 || tag == kTbm || tag == k4444 || tag == k1555 || tag == kTan || tag == kPrm;
}

Error readPicture(const std::vector<uint8_t> &data, Picture &out) {
    out = {};
    if (!isPicture(data))
        return Error::fail("it isn't a picture");
    const uint32_t tag = readLE32(data.data());
    const Error e = tag == kTan ? readFrames(data, out) : tag == kPrm ? readShape(data, out) : readStill(data, out);
    if (e)
        out = {};
    return e;
}

Error readAnimation(const std::vector<uint8_t> &data, Animation &out) {
    out = {};
    const Error cut = Error::fail("the animation is cut short");
    if (data.size() < 24 || readLE32(data.data()) != kRat)
        return Error::fail("it isn't an animation");
    const uint8_t *p = data.data();
    Animation read;
    read.framesPerSecond = readLE16(p + 4);
    read.length = readLE32(p + 8);
    read.hold = readLE16(p + 12);
    read.last = readLE16(p + 14);
    if (!read.last && read.length)
        read.last = read.length - 1;
    read.id = readLE32(p + 16);
    const size_t count = readLE32(p + 20);
    size_t at = 24;
    if (count > (data.size() - at) / kObjectBytes)
        return cut;
    for (size_t i = 0; i < count; ++i, at += kObjectBytes) {
        Animation::Object object;
        const std::string_view name(reinterpret_cast<const char *>(p + at), 32);
        object.file = text::toUtf8(text::CodePage::kJapanese, name.substr(0, name.find('\0')));
        object.leader = int(readLE32(p + at + 32));
        object.copyOf = int(readLE32(p + at + 36));
        object.flags = readLE32(p + at + 40);
        object.part = int(readLE32(p + at + 44));
        object.centreX = int(readLE32(p + at + 48));
        object.centreY = int(readLE32(p + at + 52));
        read.objects.push_back(std::move(object));
    }
    for (size_t i = 0; i < count; ++i) {
        if (data.size() - at < 8)
            return cut;
        const uint32_t which = readLE32(p + at);
        const size_t keys = readLE32(p + at + 4);
        at += 8;
        if (which >= count)
            return Error::fail("the animation has keys for an object it hasn't got");
        if (keys > (data.size() - at) / kKeyBytes)
            return cut;
        for (size_t k = 0; k < keys; ++k, at += kKeyBytes) {
            const auto number = [&](size_t offset) { return int(readLE32(p + at + offset)); };
            read.objects[which].keys.push_back({readLE32(p + at),
                                                readLE32(p + at + 4),
                                                {number(8), number(12), number(16)},
                                                {number(20), number(24)},
                                                number(28),
                                                number(32),
                                                number(36)});
        }
    }
    out = std::move(read);
    return Error::success();
}

} // namespace reluva::ikusa::galaxyangel
