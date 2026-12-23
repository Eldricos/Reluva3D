// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/yahtzee/pages/rle.h"

#include "common/bytes.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <span>

namespace reluva::yahtzee {

namespace {

constexpr size_t kHeader = 16;
constexpr size_t kPalette = 256 * 4;

int signedByte(uint8_t value) {
    return value < 128 ? value : int(value) - 256;
}

} // namespace

struct RleImage::Data {
    std::vector<uint8_t> bytes;
    struct Record {
        size_t offset;
        size_t size;
    };
    std::vector<Record> records;
    int width = 0;
    int height = 0;
    int bits = 0;
    bool base = false;

    std::array<uint8_t, 4> color(const uint8_t *pixel) const {
        if (bits == 8)
            pixel = bytes.data() + kHeader + size_t(*pixel) * 4;
        if (bits == 8 || bits == 24)
            return {pixel[2], pixel[1], pixel[0], 255};
        const auto packed = readLE16(pixel);
        const int greenBits = bits - 10;
        const int greenMax = (1 << greenBits) - 1;
        return {uint8_t(((packed >> (5 + greenBits)) & 31) * 255 / 31),
                uint8_t(((packed >> 5) & greenMax) * 255 / greenMax), uint8_t((packed & 31) * 255 / 31), 255};
    }

    bool writeRun(std::span<const uint8_t> &source, image::Image &image, size_t &position, int count,
                  bool repeat) const {
        const size_t pixelBytes = size_t((bits + 7) / 8);
        const size_t needed = (repeat ? 1 : size_t(count)) * pixelBytes;
        const size_t capacity = image.rgba.size() / 4;
        if (position > capacity || size_t(count) > capacity - position || needed > source.size())
            return false;
        const auto pixels = source.first(needed);
        source = source.subspan(needed);
        auto *dest = image.rgba.data() + position * 4;
        if (repeat) {
            const auto rgba = color(pixels.data());
            for (int i = 0; i < count; ++i, dest += 4)
                std::copy(rgba.begin(), rgba.end(), dest);
        } else {
            for (int i = 0; i < count; ++i, dest += 4) {
                const auto rgba = color(pixels.data() + size_t(i) * pixelBytes);
                std::copy(rgba.begin(), rgba.end(), dest);
            }
        }
        position += size_t(count);
        return true;
    }

    bool readBase(std::span<const uint8_t> source, image::Image &image) const {
        size_t position = 0;
        while (!source.empty()) {
            int count = signedByte(source.front());
            source = source.subspan(1);
            // A zero byte introduces a signed 16-bit run count (0x406120–0x4062bd).
            if (!count) {
                if (source.size() < 2)
                    return false;
                count = int16_t(readLE16(source.data()));
                source = source.subspan(2);
            }
            if (!writeRun(source, image, position, std::abs(count), count < 0))
                return false;
        }
        return position == image.rgba.size() / 4;
    }

    bool readDelta(std::span<const uint8_t> source, image::Image &image) const {
        if (source.empty() || source.front() >= height)
            return false;
        size_t position = size_t(source.front()) * width;
        size_t nextRow = position + width;
        source = source.subspan(1);
        while (source.size() >= 2) {
            const int skip = signedByte(source[0]);
            const int count = signedByte(source[1]);
            source = source.subspan(2);
            // A negative skip addresses the next row at column -skip - 1 (0x406308).
            if (skip < 0) {
                position = nextRow + size_t(-skip - 1);
                nextRow += width;
            } else {
                position += size_t(skip);
            }
            if (count) {
                if (!writeRun(source, image, position, std::abs(count), count > 0))
                    return false;
                if (position > nextRow)
                    nextRow += width;
            }
        }
        return source.empty();
    }
};

RleImage::RleImage() = default;
RleImage::~RleImage() = default;

Error RleImage::load(std::vector<uint8_t> bytes) {
    _data.reset();
    if (bytes.size() < kHeader)
        return Error::fail("Truncated RLE header");
    const auto width = readLE32(bytes.data());
    const auto height = readLE32(bytes.data() + 4);
    const auto bits = readLE16(bytes.data() + 8);
    if (width == 0 || height == 0 || width > 8192 || height > 8192 ||
        (bits != 8 && bits != 15 && bits != 16 && bits != 24))
        return Error::fail("Unsupported RLE image dimensions or color depth");
    auto data = std::make_unique<Data>();
    data->width = int(width);
    data->height = int(height);
    data->bits = bits;
    data->base = readLE16(bytes.data() + 14) != 0;
    const size_t count = data->base ? readLE16(bytes.data() + 12) : 1;
    size_t offset = kHeader + (bits == 8 ? kPalette : 0);
    if (count == 0 || offset > bytes.size() || count > (bytes.size() - offset) / 4)
        return Error::fail("Truncated RLE palette or frame table");
    for (size_t index = 0; index < count; ++index) {
        if (bytes.size() - offset < 4)
            return Error::fail("Truncated RLE frame length");
        const auto length = readLE32(bytes.data() + offset);
        if (length < 4 || length > bytes.size() - offset)
            return Error::fail("Invalid RLE frame length");
        data->records.push_back({offset + 4, length - 4});
        offset += length;
    }
    if (offset != bytes.size())
        return Error::fail("Extra data after the RLE frames");
    data->bytes = std::move(bytes);
    _data = std::move(data);
    return Error::success();
}

size_t RleImage::frameCount() const {
    return _data ? _data->records.size() : 0;
}

int RleImage::depth() const {
    return _data ? _data->bits : 0;
}

Error RleImage::frame(size_t index, image::Image &out) const {
    out = {};
    if (index >= frameCount())
        return Error::fail("No such RLE frame");
    const auto &data = *_data;
    image::Image result{data.width, data.height, std::vector<uint8_t>(size_t(data.width) * data.height * 4)};
    for (size_t current = 0; current <= index; ++current) {
        const auto &record = data.records[current];
        const auto source = std::span(data.bytes).subspan(record.offset, record.size);
        const bool ok = current == 0 && data.base ? data.readBase(source, result) : data.readDelta(source, result);
        if (!ok)
            return Error::fail("Invalid RLE pixels in frame " + std::to_string(current + 1));
    }
    out = std::move(result);
    return Error::success();
}

} // namespace reluva::yahtzee
