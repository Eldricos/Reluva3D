// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/mz.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstring>
#include <string_view>
#include <utility>

namespace reluva {

namespace {

constexpr size_t kParagraph = 16;

// EXEPACK's table, at the start of the segment the packed program starts
// in, and the code after it. The entry's offset is the table's size, which
// tells the two kinds apart.
constexpr size_t kOldTable = 16;
constexpr size_t kNewTable = 18; // one more word, before its "RB"
// What the unpacking code says when it fails: the relocations follow it.
constexpr std::string_view kMessage = "Packed file is corrupt";

// The table's size, or 0 if the program isn't EXEPACK's.
size_t exepackTable(const MzImage &program) {
    const size_t size = program.entry.offset;
    const size_t at = size_t(program.entry.segment) * kParagraph;
    if ((size != kOldTable && size != kNewTable) || at + size > program.image.size())
        return 0;
    return std::memcmp(&program.image[at + size - 2], "RB", 2) == 0 ? size : 0;
}

// The blocks, from the last byte of `packed` down, onto the end of `out`,
// which starts as the packed bytes do: it's done in place.
bool unpackBlocks(std::span<const uint8_t> packed, std::vector<uint8_t> &out) {
    size_t from = packed.size();
    size_t to = out.size();
    while (from > 0 && packed[from - 1] == 0xff)
        --from;
    for (;;) {
        if (from < 3)
            return false;
        const uint8_t command = packed[from - 1];
        const size_t count = size_t(packed[from - 2]) << 8 | packed[from - 3];
        from -= 3;
        const bool fill = (command & 0xfe) == 0xb0;
        if (!fill && (command & 0xfe) != 0xb2)
            return false;
        const size_t taken = fill ? 1 : count;
        if (taken > from || count > to)
            return false;
        from -= taken;
        to -= count;
        if (fill)
            std::fill_n(out.begin() + ptrdiff_t(to), count, packed[from]);
        else
            std::copy_n(packed.begin() + ptrdiff_t(from), count, out.begin() + ptrdiff_t(to));
        // Written over what's still to be read.
        if (to < from)
            return false;
        // What's before the last block was never packed, so it's in place already.
        if (command & 1)
            return to == from;
    }
}

// Sixteen lists, one for each 64 KB of the image, that end where the unpacker does.
bool readRelocations(std::span<const uint8_t> lists, size_t imageSize, std::vector<MzImage::Address> &out) {
    size_t at = 0;
    for (uint32_t part = 0; part < 16; ++part) {
        if (at + 2 > lists.size())
            return false;
        const size_t count = readLE16(&lists[at]);
        at += 2;
        if (count * 2 > lists.size() - at)
            return false;
        for (size_t i = 0; i < count; ++i, at += 2) {
            const MzImage::Address place{uint16_t(part << 12), readLE16(&lists[at])};
            if (place.linear() + 2 > imageSize)
                return false;
            out.push_back(place);
        }
    }
    return at == lists.size();
}

} // namespace

Error parseMz(std::span<const uint8_t> file, MzImage &out) {
    out = MzImage{};
    constexpr size_t kHeader = 28;
    constexpr size_t kPage = 512;
    if (file.size() < kHeader || file[0] != 'M' || file[1] != 'Z')
        return Error::fail("Not a DOS program (no MZ header)");
    const auto word = [&](size_t at) { return readLE16(&file[at]); };
    // The last page's bytes are counted by themselves; 0 for a whole one.
    const size_t lastPage = word(2);
    const size_t pages = word(4);
    const size_t headerSize = word(8) * kParagraph;
    const size_t size = pages * kPage - (lastPage ? kPage - std::min(lastPage, kPage) : 0);
    if (pages == 0 || headerSize < kHeader || headerSize > size)
        return Error::fail("The program's header is damaged");
    if (size > file.size())
        return Error::fail("The program is cut short");
    const size_t relocationCount = word(6);
    const size_t relocationsAt = word(24);
    if (relocationsAt + relocationCount * 4 > headerSize)
        return Error::fail("The program's header is damaged");

    out.fileSize = size;
    out.image.assign(file.begin() + ptrdiff_t(headerSize), file.begin() + ptrdiff_t(size));
    out.stack = {word(14), word(16)};
    out.entry = {word(22), word(20)};
    for (size_t i = 0; i < relocationCount; ++i)
        out.relocations.push_back({word(relocationsAt + i * 4 + 2), word(relocationsAt + i * 4)});
    return Error::success();
}

bool isExepacked(const MzImage &program) {
    return exepackTable(program) != 0;
}

Error unpackExepack(MzImage &program) {
    const size_t tableSize = exepackTable(program);
    if (tableSize == 0)
        return Error::fail("The program isn't packed by EXEPACK");
    const Error damaged = Error::fail("The packed program is damaged");
    const size_t unpacker = size_t(program.entry.segment) * kParagraph;
    const auto word = [&](size_t index) { return readLE16(&program.image[unpacker + index * 2]); };

    MzImage out;
    out.fileSize = program.fileSize;
    out.entry = {word(1), word(0)};
    out.stack = {word(5), word(4)};
    const size_t unpackerSize = word(3);
    // The paragraphs between the packed bytes and the table, and one more.
    const size_t skipped = tableSize == kNewTable ? size_t(word(7)) - 1 : 0;
    if (unpackerSize < tableSize || unpackerSize > program.image.size() - unpacker || skipped > unpacker / kParagraph)
        return damaged;

    const std::span<const uint8_t> packed(program.image.data(), unpacker - skipped * kParagraph);
    out.image.resize(size_t(word(6)) * kParagraph);
    if (out.image.size() < packed.size())
        return damaged;
    std::copy(packed.begin(), packed.end(), out.image.begin());
    if (!unpackBlocks(packed, out.image))
        return damaged;

    const std::span<const uint8_t> code(program.image.data() + unpacker, unpackerSize);
    const auto message = std::search(code.begin(), code.end(), kMessage.begin(), kMessage.end());
    if (message == code.end() || !readRelocations(std::span(message + ptrdiff_t(kMessage.size()), code.end()),
                                                  out.image.size(), out.relocations))
        return damaged;
    program = std::move(out);
    return Error::success();
}

} // namespace reluva
