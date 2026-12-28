// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phar Lap's P3 programs: the header after the MZ stub that e_lfanew
// names, and the load image, run-length packed or not (docs/common/p3.md).

#include "common/p3.h"

#include <algorithm>
#include <string>

namespace reluva {

namespace {

constexpr size_t kHeader = 0x80; // the fields read; the header itself is longer
constexpr uint32_t kPackedFlag = 0x1;

uint32_t read16(std::span<const uint8_t> d, size_t at) {
    return uint32_t(d[at]) | uint32_t(d[at + 1]) << 8;
}

uint32_t read32(std::span<const uint8_t> d, size_t at) {
    return read16(d, at) | read16(d, at + 2) << 16;
}

} // namespace

Error parseP3(std::span<const uint8_t> file, P3Image &image) {
    image = P3Image{};
    if (file.size() >= 0x40 && file[0] == 'M' && file[1] == 'Z')
        image.start = read32(file, 0x3c);
    const size_t h = image.start;
    if (h + kHeader > file.size() || file[h] != 'P')
        return Error::fail("not a Phar Lap program");
    if (file[h + 1] == '2')
        return Error::fail("a Phar Lap 286 program (P2), which isn't supported");
    if (file[h + 1] != '3')
        return Error::fail("not a Phar Lap program");
    if (const uint32_t level = read16(file, h + 2); level != 1)
        return Error::fail("a Phar Lap program in segments (level " + std::to_string(level) +
                           "), which isn't supported; only flat ones are");
    if (read32(file, h + 0x18))
        return Error::fail("a Phar Lap program with relocations, which isn't supported");
    if (read32(file, h + 0x5e))
        return Error::fail("a Phar Lap program loaded at an offset, which isn't supported");
    image.imageOffset = uint32_t(h) + read32(file, h + 0x26);
    image.imageBytes = read32(file, h + 0x2a);
    image.minimumExtra = read32(file, h + 0x56);
    image.maximumExtra = read32(file, h + 0x5a);
    image.esp = read32(file, h + 0x62);
    image.eip = read32(file, h + 0x68);
    image.packed = read16(file, h + 0x72) & kPackedFlag;
    image.memoryBytes = image.packed ? read32(file, h + 0x74) : image.imageBytes;
    if (uint64_t(image.imageOffset) + image.imageBytes > file.size())
        return Error::fail("the Phar Lap program's image runs past the file's end");
    if (image.eip >= image.memoryBytes)
        return Error::fail("the Phar Lap program starts outside its image");
    return {};
}

Error loadP3(std::span<const uint8_t> file, const P3Image &image, std::vector<uint8_t> &out) {
    const std::span<const uint8_t> in = file.subspan(image.imageOffset, image.imageBytes);
    out.clear();
    if (!image.packed) {
        out.assign(in.begin(), in.end());
        return {};
    }
    out.reserve(image.memoryBytes);
    // Blocks: a word; bit 15 clear, that many bytes as they are; set, its
    // low 15 bits as a count of bytes made of a string, repeated, whose
    // length is the next byte, then the string. A length of 0 is zeros.
    for (size_t i = 0; i < in.size();) {
        if (i + 2 > in.size())
            return Error::fail("the Phar Lap program's packed image ends in a block");
        const uint32_t word = read16(in, i);
        i += 2;
        const uint32_t count = word & 0x7fff;
        if (out.size() + count > image.memoryBytes)
            return Error::fail("the Phar Lap program's packed image is larger than its header says");
        if (!(word & 0x8000)) {
            if (i + count > in.size())
                return Error::fail("the Phar Lap program's packed image ends in a block");
            out.insert(out.end(), in.begin() + ptrdiff_t(i), in.begin() + ptrdiff_t(i + count));
            i += count;
            continue;
        }
        if (i >= in.size())
            return Error::fail("the Phar Lap program's packed image ends in a block");
        const size_t length = in[i++];
        if (i + length > in.size())
            return Error::fail("the Phar Lap program's packed image ends in a block");
        if (!length) {
            out.insert(out.end(), count, 0);
        } else {
            for (uint32_t n = 0; n < count; ++n)
                out.push_back(in[i + n % length]);
        }
        i += length;
    }
    if (out.size() != image.memoryBytes)
        return Error::fail("the Phar Lap program's packed image is smaller than its header says");
    return {};
}

} // namespace reluva
