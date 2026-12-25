// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/dos_program.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstring>
#include <optional>
#include <string_view>
#include <utility>

namespace reluva {

namespace {

constexpr size_t kHeaderSize = 0x1c;
constexpr size_t kParagraph = 16;
constexpr uint16_t kPackedSignature = 0x4252; // "RB"

// The unpacking code's error message: the packed relocations come after it.
constexpr std::string_view kCorruptMessage = "Packed file is corrupt";

// What EXEPACK's code keeps in front of itself, where the packed file starts.
struct PackedHeader {
    size_t at = 0; // in the image; the packed bytes come before it
    size_t size = 0;
    size_t gap = 0;       // bytes between the packed ones and it
    size_t blockSize = 0; // it, its code and its relocations
    size_t unpackedSize = 0;
};

std::optional<PackedHeader> findPackedHeader(const DosProgram &program) {
    const std::vector<uint8_t> &image = program.image;
    // The program starts right after the header, and the signature ends it.
    PackedHeader h;
    h.at = program.codeSegment * kParagraph;
    h.size = program.codeOffset;
    if ((h.size != 16 && h.size != 18) || h.at + h.size > image.size() ||
        readLE16(&image[h.at + h.size - 2]) != kPackedSignature)
        return std::nullopt;
    h.blockSize = readLE16(&image[h.at + 6]);
    h.unpackedSize = readLE16(&image[h.at + 12]) * kParagraph;
    if (h.size == 18) // one more than how many paragraphs there are
        h.gap = size_t(std::max(readLE16(&image[h.at + 14]) - 1, 0)) * kParagraph;
    return h;
}

// Unpacks in one buffer from the end down, as EXEPACK's code does: what's
// left in front of the last block stays as it was.
Error unpack(const std::vector<uint8_t> &image, const PackedHeader &h, std::vector<uint8_t> &out) {
    if (h.gap > h.at)
        return Error::fail("The packed program's header is damaged");
    size_t from = h.at - h.gap;
    size_t to = h.unpackedSize;
    out.assign(image.begin(), image.begin() + ptrdiff_t(from));
    out.resize(std::max(from, to));
    while (from > 0 && out[from - 1] == 0xff) // padding, to a whole paragraph
        --from;

    for (bool last = false; !last;) {
        if (from < 3)
            return Error::fail("The packed program is cut short");
        const uint8_t block = out[from - 1];
        size_t count = readLE16(&out[from - 3]);
        from -= 3;
        last = block & 1;
        const bool fill = (block & 0xfe) == 0xb0;
        if (!fill && (block & 0xfe) != 0xb2)
            return Error::fail("The packed program is damaged");
        if (count > to || (fill ? 1 : count) > from)
            return Error::fail("The packed program is cut short");
        if (fill) {
            const uint8_t value = out[--from];
            to -= count;
            std::fill_n(out.begin() + ptrdiff_t(to), count, value);
        } else {
            for (; count; --count) // the two may overlap
                out[--to] = out[--from];
        }
    }
    out.resize(h.unpackedSize);
    return Error::success();
}

// The packed relocations: for each 64 KB, how many, then their offsets in it.
Error readPackedRelocations(const std::vector<uint8_t> &image, const PackedHeader &h, size_t unpackedSize,
                            std::vector<uint32_t> &out) {
    const size_t end = std::min(h.at + h.blockSize, image.size());
    const auto last = image.begin() + ptrdiff_t(std::max(end, h.at));
    const auto message =
        std::search(image.begin() + ptrdiff_t(h.at), last, kCorruptMessage.begin(), kCorruptMessage.end());
    if (message == last)
        return Error::fail("The packed program has no relocations");
    size_t at = size_t(message - image.begin()) + kCorruptMessage.size();
    for (uint32_t part = 0; part < 16; ++part) {
        if (at + 2 > end)
            return Error::fail("The packed program's relocations are cut short");
        const size_t count = readLE16(&image[at]);
        at += 2;
        if (at + count * 2 > end)
            return Error::fail("The packed program's relocations are cut short");
        for (size_t i = 0; i < count; ++i, at += 2) {
            const uint32_t offset = part << 16 | readLE16(&image[at]);
            if (offset + 2 > unpackedSize)
                return Error::fail("The packed program's relocations are past its end");
            out.push_back(offset);
        }
    }
    return Error::success();
}

} // namespace

Error readDosProgram(const std::vector<uint8_t> &file, DosProgram &out) {
    out = DosProgram{};
    if (file.size() < kHeaderSize || std::memcmp(file.data(), "MZ", 2) != 0)
        return Error::fail("Not a DOS program (no MZ header)");
    const auto field = [&](size_t at) { return readLE16(&file[at]); };
    const size_t imageStart = field(0x08) * kParagraph;
    // The size is in 512-byte pages, and how much of the last is used (0: all).
    const size_t lastPage = field(0x02) % 512;
    const size_t end = field(0x04) * size_t(512) - (lastPage ? 512 - lastPage : 0);
    if (field(0x04) == 0 || end > file.size() || imageStart > end)
        return Error::fail("The program is cut short");
    out.image.assign(file.begin() + ptrdiff_t(imageStart), file.begin() + ptrdiff_t(end));
    out.stackSegment = field(0x0e);
    out.stackOffset = field(0x10);
    out.codeOffset = field(0x14);
    out.codeSegment = field(0x16);

    const size_t count = field(0x06);
    const size_t table = field(0x18);
    if (table + count * 4 > file.size())
        return Error::fail("The program's relocations are cut short");
    for (size_t i = 0; i < count; ++i) {
        const uint32_t offset = field(table + i * 4 + 2) * uint32_t(kParagraph) + field(table + i * 4);
        if (offset + 2 > out.image.size())
            return Error::fail("The program's relocations are past its end");
        out.relocations.push_back(offset);
    }

    const std::optional<PackedHeader> header = findPackedHeader(out);
    if (!header)
        return Error::success();
    DosProgram unpacked;
    unpacked.packed = true;
    unpacked.codeOffset = readLE16(&out.image[header->at]);
    unpacked.codeSegment = readLE16(&out.image[header->at + 2]);
    unpacked.stackOffset = readLE16(&out.image[header->at + 8]);
    unpacked.stackSegment = readLE16(&out.image[header->at + 10]);
    if (Error err = unpack(out.image, *header, unpacked.image))
        return err;
    if (Error err = readPackedRelocations(out.image, *header, unpacked.image.size(), unpacked.relocations))
        return err;
    out = std::move(unpacked);
    return Error::success();
}

} // namespace reluva
