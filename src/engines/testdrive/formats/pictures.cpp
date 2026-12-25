// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/formats/pictures.h"

#include "common/arc.h"
#include "common/bytes.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace reluva::testdrive {

namespace {

Error unpack(std::span<const uint8_t> file, std::vector<uint8_t> &out) {
    constexpr size_t kHeader = 16;
    constexpr std::array<uint8_t, 4> kMark = {'P', 'c', 'k', 'd'};
    // The program can't have more, in the PC's memory.
    constexpr size_t kMost = 640 * 1024;
    if (file.size() < kHeader || !std::ranges::equal(file.first(kMark.size()), kMark))
        return Error::fail("not one of the game's picture files");
    const std::span<const uint8_t> packed = file.subspan(kHeader);
    const size_t size = readLE32(&file[8]);
    if (packed.size() != readLE32(&file[4]) || size > kMost ||
        unpackArc(ArcMethod(readLE16(&file[12])), packed, size, out) || arcCrc(out) != readLE16(&file[14]))
        return Error::fail("cut short or damaged");
    return Error::success();
}

int16_t readSigned(const uint8_t *p) {
    return int16_t(readLE16(p));
}

bool readShape(std::span<const uint8_t> bytes, Shape &out) {
    constexpr size_t kHeader = 16;
    // None is larger than the screen, 320 by 200.
    constexpr size_t kWidest = 40;
    constexpr size_t kHighest = 200;
    if (bytes.size() < kHeader)
        return false;
    const size_t rowBytes = readLE16(&bytes[0]);
    const size_t planeBytes = rowBytes * readLE16(&bytes[2]);
    out.width = int(rowBytes) * 8;
    out.height = readLE16(&bytes[2]);
    out.hotSpot = {readSigned(&bytes[4]), readSigned(&bytes[6])};
    out.place = {readLE16(&bytes[8]), readLE16(&bytes[10])};
    if (rowBytes > kWidest || size_t(out.height) > kHighest)
        return false;
    std::span<const uint8_t> stored = bytes.subspan(kHeader);
    // Each byte's low half is the screen's planes that a stored one goes to,
    // none ending them (0x6ed3). The second's high half is planes that are
    // all 1 (0x6f6a), and the first's those that are all 0 (0x6f16).
    out.pixels.assign(planeBytes * 8, bytes[13] >> 4);
    for (const uint8_t planes : bytes.subspan(12, 4)) {
        const uint8_t drawn = planes & 0xf;
        if (drawn == 0)
            break;
        if (planeBytes > stored.size())
            return false;
        for (size_t i = 0; i < out.pixels.size(); ++i)
            if (stored[i / 8] >> (7 - i % 8) & 1)
                out.pixels[i] |= drawn;
        stored = stored.subspan(planeBytes);
    }
    return true;
}

} // namespace

Error readPictures(std::span<const uint8_t> file, std::vector<Shape> &out) {
    out.clear();
    std::vector<uint8_t> bytes;
    if (Error err = unpack(file, bytes))
        return err;
    constexpr size_t kTable = 6;
    constexpr size_t kEntry = 4;
    const Error damaged = Error::fail("damaged");
    if (bytes.size() < kTable)
        return damaged;
    const size_t count = readLE16(&bytes[4]);
    const size_t start = kTable + count * 2 * kEntry;
    if (start > bytes.size())
        return damaged;
    for (size_t i = 0; i < count; ++i) {
        Shape shape;
        const uint8_t *name = &bytes[kTable + i * kEntry];
        // Shorter ones end in spaces, or in a 0 with anything after it.
        shape.name.assign(name, std::find(name, name + kEntry, uint8_t(0)));
        while (!shape.name.empty() && shape.name.back() == ' ')
            shape.name.pop_back();
        const size_t at = readLE32(&bytes[kTable + (count + i) * kEntry]);
        if (at > bytes.size() - start || !readShape(std::span<const uint8_t>(bytes).subspan(start + at), shape))
            return damaged;
        out.push_back(std::move(shape));
    }
    return Error::success();
}

const Shape *findShape(const std::vector<Shape> &shapes, std::string_view name) {
    const auto found = std::ranges::find(shapes, name, &Shape::name);
    return found == shapes.end() ? nullptr : &*found;
}

} // namespace reluva::testdrive
