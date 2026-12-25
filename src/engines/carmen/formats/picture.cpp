// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/formats/picture.h"

#include "common/bytes.h"

#include <algorithm>
#include <utility>

namespace reluva::carmen {

namespace {

constexpr size_t kPictureHeader = 6;
constexpr size_t kSetHeader = 2;
// The game counts an unpacked picture's bytes, with its header, in 16 bits.
constexpr size_t kLargest = 0xffff - kPictureHeader;

constexpr size_t kWindow = 1024;
constexpr size_t kWindowStart = 0x3be;
constexpr size_t kShortestCopy = 3;

// Both unpack all of `in` to fill `out` exactly, and are false if it doesn't.
bool unpackRuns(std::span<const uint8_t> in, std::vector<uint8_t> &out) {
    size_t from = 0;
    size_t to = 0;
    while (to < out.size()) {
        if (from + 1 >= in.size())
            return false;
        const size_t code = in[from++];
        const bool run = code >= 128;
        const size_t length = run ? 256 - code : code + 1;
        const size_t taken = run ? 1 : length;
        if (length > out.size() - to || taken > in.size() - from)
            return false;
        if (run)
            std::fill_n(out.begin() + ptrdiff_t(to), length, in[from]);
        else
            std::copy_n(in.begin() + ptrdiff_t(from), length, out.begin() + ptrdiff_t(to));
        from += taken;
        to += length;
    }
    return from == in.size();
}

bool unpackWindow(std::span<const uint8_t> in, std::vector<uint8_t> &out) {
    std::array<uint8_t, kWindow> window{};
    size_t at = kWindowStart;
    size_t from = 0;
    size_t to = 0;
    const auto put = [&](uint8_t byte) {
        out[to++] = byte;
        window[at] = byte;
        at = (at + 1) % kWindow;
    };
    unsigned flags = 0;
    for (int item = 0; to < out.size(); item = (item + 1) % 8, flags >>= 1) {
        if (!item) {
            if (from == in.size())
                return false;
            flags = in[from++];
        }
        if (flags & 1) {
            if (from == in.size())
                return false;
            put(in[from++]);
            continue;
        }
        if (in.size() - from < 2)
            return false;
        const unsigned copy = readBE16(in.data() + from);
        from += 2;
        const size_t length = (copy >> 10) + kShortestCopy;
        if (length > out.size() - to)
            return false;
        for (size_t i = 0; i < length; ++i)
            put(window[(copy + i) % kWindow]);
    }
    return from == in.size();
}

} // namespace

Error readPicture(std::span<const uint8_t> data, Picture &out) {
    if (data.size() < kPictureHeader)
        return Error::fail("The picture is cut short");
    Picture picture;
    picture.height = readLE16(data.data());
    picture.width = readLE16(data.data() + 2);
    const unsigned flags = readLE16(data.data() + 4);
    picture.bits = flags & 0x8000 ? int(flags >> 12 & 7) + 1 : 1;
    picture.packing = int(flags >> 8 & 15);
    if (!picture.height || !picture.width || (picture.bits != 4 && picture.bits != 1) || picture.packing > 4)
        return Error::fail("The picture is of a kind the game doesn't have");
    const size_t rowBytes = (size_t(picture.width) * size_t(picture.bits) + 7) / 8;
    const auto height = size_t(picture.height);
    if (rowBytes * height > kLargest)
        return Error::fail("The picture is too large");

    std::vector<uint8_t> bytes(rowBytes * height);
    const auto packed = data.subspan(kPictureHeader);
    bool whole = false;
    if (!picture.packing) {
        whole = packed.size() == bytes.size();
        if (whole)
            std::ranges::copy(packed, bytes.begin());
    } else {
        whole = picture.packing <= 2 ? unpackRuns(packed, bytes) : unpackWindow(packed, bytes);
    }
    if (!whole)
        return Error::fail("The picture is damaged");

    const bool columns = picture.packing == 2 || picture.packing == 4;
    picture.pixels.reserve(height * size_t(picture.width));
    for (size_t y = 0; y < height; ++y)
        for (size_t bit = 0; bit < size_t(picture.width) * size_t(picture.bits); bit += size_t(picture.bits)) {
            const uint8_t byte = columns ? bytes[bit / 8 * height + y] : bytes[y * rowBytes + bit / 8];
            picture.pixels.push_back(uint8_t(byte >> (8 - size_t(picture.bits) - bit % 8) & ((1 << picture.bits) - 1)));
        }
    out = std::move(picture);
    return Error::success();
}

Error readPalette(std::span<const uint8_t> data, Colors &out) {
    constexpr size_t kVga = 3;
    if (data.size() < kPaletteSize)
        return Error::fail("The palette is cut short");
    const auto levels = data.subspan(kVga, size_t(kColors) * 3);
    if (data[2] != kColors || std::ranges::any_of(levels, [](uint8_t level) { return level > 63; }))
        return Error::fail("The palette is damaged");
    const auto widened = [&](size_t i) { return uint8_t(levels[i] << 2 | levels[i] >> 4); };
    for (size_t i = 0; i < size_t(kColors); ++i)
        out[i] = {widened(i * 3), widened(i * 3 + 1), widened(i * 3 + 2)};
    return Error::success();
}

Error readPalettes(std::span<const uint8_t> data, std::vector<Colors> &out) {
    if (data.empty() || data.size() % kPaletteSize)
        return Error::fail("The palettes are cut short");
    std::vector<Colors> palettes(data.size() / kPaletteSize);
    for (size_t i = 0; i < palettes.size(); ++i)
        if (Error err = readPalette(data.subspan(i * kPaletteSize), palettes[i]))
            return err;
    out = std::move(palettes);
    return Error::success();
}

Error readPictureSet(std::span<const uint8_t> data, PictureSet &out) {
    if (data.size() < kSetHeader)
        return Error::fail("The set of pictures is cut short");
    PictureSet set{data[0], std::nullopt};
    const bool own = !data[1];
    if (data.size() != kSetHeader + (own ? kPaletteSize : 0))
        return Error::fail("The set of pictures is damaged");
    if (own)
        if (Error err = readPalette(data.subspan(kSetHeader), set.colors.emplace()))
            return err;
    out = set;
    return Error::success();
}

image::Image toImage(const Picture &picture, const Colors &colors, bool seeThrough) {
    constexpr Color kShape{255, 255, 255};
    image::Image image;
    image.w = picture.width;
    image.h = picture.height;
    image.rgba.reserve(picture.pixels.size() * 4);
    for (const uint8_t pixel : picture.pixels) {
        const Color color = picture.bits == 1 && pixel ? kShape : colors[pixel];
        image.rgba.insert(image.rgba.end(), {color.r, color.g, color.b, uint8_t(seeThrough && !pixel ? 0 : 255)});
    }
    return image;
}

} // namespace reluva::carmen
