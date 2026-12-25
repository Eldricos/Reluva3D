// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/mz.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstring>
#include <span>
#include <string_view>
#include <utility>

namespace reluva {

namespace {

constexpr size_t kHeaderSize = 0x1c;
constexpr size_t kPage = 512;
constexpr size_t kParagraph = 16;

// EXEPACK's own header is where the packed program's code segment starts,
// and ends where the program does start.
constexpr size_t kPackedHeaderSize = 18;
constexpr uint16_t kPackedSignature = 0x4252; // "RB"
// The end of EXEPACK's code: the relocations follow it.
constexpr std::string_view kPackedMessage = "Packed file is corrupt";
constexpr uint32_t kPackedRelocationLists = 16;

// A block's command; the last block's has kLastBlock too.
constexpr uint8_t kFillBlock = 0xb0;
constexpr uint8_t kCopyBlock = 0xb2;
constexpr uint8_t kLastBlock = 1;

struct Reader {
    std::span<const uint8_t> bytes;

    bool fits(size_t at, size_t count) const { return at <= bytes.size() && count <= bytes.size() - at; }
    uint16_t u16(size_t at) const { return fits(at, 2) ? readLE16(bytes.data() + at) : 0; }
};

Error corrupt() {
    return Error::fail("The program's packed data is damaged");
}

// Unpacks `memory`, which holds `packedSize` bytes of packed data at its
// start and has room for the program. Blocks are read from the end of the
// data down and written from the end of the program down, over what's been
// read; the bytes before the last block were never packed.
Error unpackBlocks(std::vector<uint8_t> &memory, size_t packedSize) {
    size_t from = packedSize;
    size_t to = memory.size();
    // It was padded to a whole paragraph.
    while (from && packedSize - from < kParagraph && memory[from - 1] == 0xff)
        --from;
    for (bool last = false; !last;) {
        if (from < 3)
            return corrupt();
        const uint8_t command = memory[from - 1];
        const size_t length = readLE16(memory.data() + from - 3);
        from -= 3;
        last = command & kLastBlock;
        const bool fill = (command & ~kLastBlock) == kFillBlock;
        if (!fill && (command & ~kLastBlock) != kCopyBlock)
            return corrupt();
        const size_t taken = fill ? 1 : length;
        if (taken > from || length > to || to - length < from - taken)
            return corrupt();
        from -= taken;
        to -= length;
        if (fill)
            std::fill_n(memory.begin() + ptrdiff_t(to), length, uint8_t(memory[from]));
        else
            std::memmove(memory.data() + to, memory.data() + from, length);
    }
    return Error::success();
}

Error unpack(MzImage &image) {
    const Reader r{image.memory};
    if (image.start.offset != kPackedHeaderSize)
        return Error::fail("The program is packed by a version of EXEPACK that Reluva doesn't know");
    if (image.start.position() < kPackedHeaderSize)
        return corrupt();
    const size_t header = image.start.position() - kPackedHeaderSize;
    const MzImage::Address start{r.u16(header + 2), r.u16(header)};
    const MzImage::Address stack{r.u16(header + 10), r.u16(header + 8)};
    const size_t size = size_t(r.u16(header + 12)) * kParagraph;
    // The paragraphs between the packed data and this header, and one.
    const size_t skipped = r.u16(header + 14);
    if (!skipped || (skipped - 1) * kParagraph > header)
        return corrupt();
    const size_t packedSize = header - (skipped - 1) * kParagraph;

    const auto code = image.memory.begin() + ptrdiff_t(header);
    const auto message = std::search(code, image.memory.end(), kPackedMessage.begin(), kPackedMessage.end());
    if (message == image.memory.end() || size < packedSize)
        return corrupt();
    size_t at = size_t(message - image.memory.begin()) + kPackedMessage.size();
    std::vector<uint32_t> relocations;
    for (uint32_t list = 0; list < kPackedRelocationLists; ++list) {
        const size_t count = r.u16(at);
        if (!r.fits(at, 2) || !r.fits(at + 2, count * 2))
            return corrupt();
        for (size_t i = 0; i < count; ++i)
            relocations.push_back((list << 16) + r.u16(at + 2 + i * 2));
        at += 2 + count * 2;
    }

    image.memory.resize(packedSize);
    image.memory.resize(size);
    if (Error err = unpackBlocks(image.memory, packedSize))
        return err;
    image.relocations = std::move(relocations);
    image.start = start;
    image.stack = stack;
    image.packed = true;
    return Error::success();
}

} // namespace

Error parseMz(const std::vector<uint8_t> &file, MzImage &out) {
    out = MzImage{};
    const Reader r{file};
    if (!r.fits(0, kHeaderSize) || r.u16(0) != 0x5a4d)
        return Error::fail("Not a DOS program (no MZ header)");
    const size_t lastPage = r.u16(2); // the bytes used of it; 0 for all
    const size_t pages = r.u16(4);
    const size_t begin = size_t(r.u16(8)) * kParagraph;
    if (!pages || lastPage > kPage)
        return Error::fail("The program's header is damaged");
    const size_t end = pages * kPage - (lastPage ? kPage - lastPage : 0);
    if (end < begin || end > file.size())
        return Error::fail("The program is cut short");

    MzImage image;
    image.memory.assign(file.begin() + ptrdiff_t(begin), file.begin() + ptrdiff_t(end));
    image.stack = {r.u16(0x0e), r.u16(0x10)};
    image.start = {r.u16(0x16), r.u16(0x14)};
    const size_t count = r.u16(6);
    const size_t table = r.u16(0x18);
    if (!r.fits(table, count * 4))
        return Error::fail("The program's relocations are past its end");
    for (size_t i = 0; i < count; ++i) {
        const MzImage::Address at{r.u16(table + i * 4 + 2), r.u16(table + i * 4)};
        image.relocations.push_back(uint32_t(at.position()));
    }

    const size_t start = image.start.position();
    if (image.start.offset >= 2 && Reader{image.memory}.u16(start - 2) == kPackedSignature)
        if (Error err = unpack(image))
            return err;
    const Reader memory{image.memory};
    if (!memory.fits(image.start.position(), 1))
        return Error::fail("The program starts past its end");
    if (std::ranges::any_of(image.relocations, [&](uint32_t at) { return !memory.fits(at, 2); }))
        return Error::fail("A relocation of the program's is past its end");
    out = std::move(image);
    return Error::success();
}

} // namespace reluva
