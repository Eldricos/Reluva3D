// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "image/tiff.h"

#include "common/bytes.h"

#include <algorithm>
#include <iterator>
#include <map>

namespace reluva::image {

namespace {

enum Tag : uint16_t {
    kWidth = 256,
    kHeight = 257,
    kBits = 258,
    kCompression = 259,
    kColors = 262,
    kStripOffsets = 273,
    kSamples = 277,
    kRowsPerStrip = 278,
    kPlanes = 284,
};
constexpr Tag kUsed[] = {kWidth,        kHeight,  kBits,         kCompression, kColors,
                         kStripOffsets, kSamples, kRowsPerStrip, kPlanes};

/** The file's numbers, whichever way round it keeps them; 0 past its end. */
struct Numbers {
    const std::vector<uint8_t> &data;
    bool big;

    uint32_t u16(size_t at) const { return at + 2 > data.size() ? 0 : big ? readBE16(&data[at]) : readLE16(&data[at]); }
    uint32_t u32(size_t at) const { return at + 4 > data.size() ? 0 : big ? readBE32(&data[at]) : readLE32(&data[at]); }
};

} // namespace

bool isTiff(const std::vector<uint8_t> &data) {
    return data.size() >= 8 && (readBE32(data.data()) == 0x4d4d002a || readBE32(data.data()) == 0x49492a00);
}

Error decodeTiff(const std::vector<uint8_t> &data, Image &out) {
    out = Image{};
    if (!isTiff(data))
        return Error::fail("Not a TIFF file");
    const Numbers in{data, data[0] == 'M'};
    std::map<uint32_t, std::vector<uint32_t>> fields;
    const size_t start = in.u32(4);
    for (size_t i = 0; i < in.u16(start); ++i) {
        const size_t entry = start + 2 + i * 12;
        const uint32_t tag = in.u16(entry);
        if (std::find(std::begin(kUsed), std::end(kUsed), tag) == std::end(kUsed) || fields.count(tag))
            continue;
        const uint32_t type = in.u16(entry + 2);
        const size_t count = in.u32(entry + 4);
        if ((type != 3 && type != 4) || count > data.size())
            continue;
        const size_t each = type == 3 ? 2 : 4;
        // Up to four bytes are in the entry itself, more are where it says.
        const size_t at = each * count <= 4 ? entry + 8 : in.u32(entry + 8);
        std::vector<uint32_t> &values = fields[tag];
        for (size_t n = 0; n < count; ++n)
            values.push_back(each == 2 ? in.u16(at + n * 2) : in.u32(at + n * 4));
    }
    const auto field = [&](uint32_t tag, uint32_t missing) {
        const auto found = fields.find(tag);
        return found == fields.end() || found->second.empty() ? missing : found->second.front();
    };
    const uint32_t width = field(kWidth, 0);
    const uint32_t height = field(kHeight, 0);
    const uint32_t samples = field(kSamples, 1);
    if (field(kCompression, 1) != 1 || field(kColors, 0) != 2 || field(kBits, 1) != 8 || field(kPlanes, 1) != 1 ||
        samples < 3)
        return Error::fail("The TIFF isn't of a kind read");
    constexpr uint32_t kMostSide = 16384;
    if (width == 0 || height == 0 || width > kMostSide || height > kMostSide)
        return Error::fail("The TIFF has no size");
    const uint32_t rows = std::max<uint32_t>(std::min(field(kRowsPerStrip, height), height), 1);
    const std::vector<uint32_t> &strips = fields[kStripOffsets];
    Image image;
    image.w = int(width);
    image.h = int(height);
    image.rgba.assign(size_t(width) * height * 4, 255);
    for (uint32_t y = 0; y < height; ++y) {
        const size_t strip = y / rows;
        const size_t row = size_t(width) * samples;
        const size_t at = strip < strips.size() ? strips[strip] + size_t(y % rows) * row : data.size();
        if (at > data.size() || row > data.size() - at)
            return Error::fail("The TIFF is cut short");
        for (uint32_t x = 0; x < width; ++x)
            std::copy_n(&data[at + size_t(x) * samples], 3, image.pixel(int(x), int(y)));
    }
    out = std::move(image);
    return Error::success();
}

} // namespace reluva::image
