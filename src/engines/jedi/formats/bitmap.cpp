// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/bitmap.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstring>
#include <string>

namespace reluva::jedi {

namespace {

constexpr size_t kHeaderSize = 32;
constexpr size_t kPartHeaderSize = 28;
constexpr size_t kPartFlagsAt = 24;
// Offsets to a file's parts count from after its rate and a byte of 2.
constexpr size_t kPartsBase = kHeaderSize + 2;

// Takes w * h pixels at `at`.
bool takePixels(const std::vector<uint8_t> &data, size_t at, Picture &out) {
    const size_t size = size_t(out.w) * size_t(out.h);
    if (at > data.size() || size > data.size() - at)
        return false;
    out.pixels.assign(data.begin() + std::ptrdiff_t(at), data.begin() + std::ptrdiff_t(at + size));
    return true;
}

Error parseParts(const std::vector<uint8_t> &data, Bitmap &out) {
    const size_t count = readLE16(&data[10]);
    if (count == 0 || data.size() < kPartsBase + count * 4)
        return Error::fail("its list of pictures runs past the end");
    out.rate = data[kHeaderSize];
    for (size_t i = 0; i < count; ++i) {
        const size_t at = kPartsBase + size_t(readLE32(&data[kPartsBase + i * 4]));
        if (at + kPartHeaderSize > data.size())
            return Error::fail("picture " + std::to_string(i) + " is past the end");
        Bitmap::Part part;
        part.picture.w = readLE16(&data[at]);
        part.picture.h = readLE16(&data[at + 2]);
        part.flags = data[at + kPartFlagsAt];
        if (!takePixels(data, at + kPartHeaderSize, part.picture))
            return Error::fail("picture " + std::to_string(i) + " runs past the end");
        if (part.picture.pixels.empty())
            return Error::fail("picture " + std::to_string(i) + " has no size");
        out.parts.push_back(std::move(part));
    }
    return Error::success();
}

} // namespace

Error unpackColumns(const std::vector<uint8_t> &data, size_t base, size_t table, Packing packing, Picture &out) {
    if (table > data.size() || size_t(out.w) * 4 > data.size() - table)
        return Error::fail("its columns' offsets run past the end");
    out.pixels.assign(size_t(out.w) * size_t(out.h), 0);
    for (int x = 0; x < out.w; ++x) {
        size_t at = base + readLE32(&data[table + size_t(x) * 4]);
        uint8_t *column = out.pixels.data() + size_t(x) * size_t(out.h);
        for (size_t y = 0; y < size_t(out.h);) {
            const Error bad = Error::fail("column " + std::to_string(x) + " is damaged");
            if (at >= data.size())
                return bad;
            const uint8_t code = data[at++];
            const bool run = code > 128;
            const size_t count = run ? code - 128u : code;
            const size_t bytes = !run ? count : packing == Packing::kRuns ? 1 : 0;
            if (count == 0 || count > size_t(out.h) - y || bytes > data.size() - at)
                return bad;
            if (!run)
                std::copy_n(&data[at], count, column + y);
            else if (packing == Packing::kRuns)
                std::fill_n(column + y, count, data[at]);
            at += bytes;
            y += count;
        }
    }
    return Error::success();
}

Error parseBitmap(const std::vector<uint8_t> &data, Bitmap &out) {
    out = {};
    if (data.size() < kHeaderSize || std::memcmp(data.data(), "BM \x1e", 4) != 0)
        return Error::fail("no BM header");
    Bitmap::Part part;
    part.picture.w = readLE16(&data[4]);
    part.picture.h = readLE16(&data[6]);
    part.flags = data[12];
    // One column of more than one pixel stands for a file of several
    // pictures, its height then the size of what follows.
    if (part.picture.w == 1 && part.picture.h != 1)
        return parseParts(data, out);

    const int packing = readLE16(&data[14]);
    if (packing == int(Packing::kNone)) {
        if (!takePixels(data, kHeaderSize, part.picture))
            return Error::fail("its pixels run past the end");
    } else if (packing == int(Packing::kRuns) || packing == int(Packing::kSeeThrough)) {
        const size_t table = kHeaderSize + size_t(readLE32(&data[16]));
        if (Error err = unpackColumns(data, kHeaderSize, table, Packing(packing), part.picture))
            return err;
    } else {
        return Error::fail("packing " + std::to_string(packing) + " isn't known");
    }
    if (part.picture.pixels.empty())
        return Error::fail("it has no size");
    out.parts.push_back(std::move(part));
    return Error::success();
}

} // namespace reluva::jedi
