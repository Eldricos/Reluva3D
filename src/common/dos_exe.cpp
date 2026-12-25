// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/dos_exe.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace reluva {

namespace {

constexpr size_t kParagraph = 16;

Error damaged() {
    return Error::fail("the program is damaged");
}

Error readPlain(std::span<const uint8_t> file, DosProgram &out) {
    constexpr size_t kHeader = 28;
    constexpr size_t kPage = 512;
    if (file.size() < kHeader || file[0] != 'M' || file[1] != 'Z')
        return Error::fail("not a DOS program");
    const auto word = [&](size_t at) { return readLE16(&file[at]); };
    const size_t lastPage = word(2);
    const size_t start = word(8) * kParagraph;
    const size_t end = word(4) * kPage - (lastPage ? kPage - std::min(lastPage, kPage) : 0);
    if (end > file.size())
        return Error::fail("the program is cut short");
    if (start < kHeader || start > end)
        return damaged();
    out = {};
    out.image.assign(file.begin() + ptrdiff_t(start), file.begin() + ptrdiff_t(end));
    out.stack = {word(14), word(16)};
    out.entry = {word(22), word(20)};
    const size_t count = word(6);
    const size_t table = word(24);
    if (table + count * 4 > start)
        return damaged();
    for (size_t i = 0; i < count; ++i)
        out.relocations.push_back({word(table + i * 4 + 2), word(table + i * 4)});
    return Error::success();
}

// The fields before the unpacking code of a program packed by EXEPACK.
struct PackHeader {
    size_t at = 0; // in the image, after the packed bytes; the unpacking code and relocations follow
    size_t size = 0;
    size_t unpackedSize = 0;
    DosProgram::Address entry;
    DosProgram::Address stack;
};

// Its last field is "RB", just before where the packed program starts. One
// longer than this isn't known (docs/common/dos-exe.md).
bool findPackHeader(const DosProgram &program, PackHeader &out) {
    constexpr size_t kLength = 16;
    const std::vector<uint8_t> &image = program.image;
    const size_t at = program.entry.segment * kParagraph;
    if (program.entry.offset != kLength || at + kLength > image.size() || image[at + kLength - 2] != 'R' ||
        image[at + kLength - 1] != 'B')
        return false;
    const auto word = [&](size_t offset) { return readLE16(&image[at + offset]); };
    out.at = at;
    out.entry = {word(2), word(0)};
    out.size = word(6);
    out.stack = {word(10), word(8)};
    out.unpackedSize = word(12) * kParagraph;
    return true;
}

// Unpacks from the end back: a run or a copy, each after its bytes with its
// length and its kind, till one marked as the last. What's before that was
// never packed.
bool unpack(std::span<const uint8_t> packed, std::vector<uint8_t> &out) {
    constexpr uint8_t kPadding = 0xff;
    constexpr uint8_t kLast = 1;
    constexpr uint8_t kRun = 0xb0;
    constexpr uint8_t kCopy = 0xb2;
    size_t from = packed.size();
    size_t to = out.size();
    while (from > 0 && packed[from - 1] == kPadding)
        from--;
    for (bool last = false; !last;) {
        if (from < 3)
            return false;
        from -= 3;
        const size_t length = readLE16(&packed[from]);
        const uint8_t kind = packed[from + 2];
        last = kind & kLast;
        const size_t taken = (kind & ~kLast) == kRun ? 1 : length;
        if (((kind & ~kLast) != kRun && (kind & ~kLast) != kCopy) || taken > from || length > to)
            return false;
        from -= taken;
        to -= length;
        if ((kind & ~kLast) == kRun)
            std::fill_n(out.begin() + ptrdiff_t(to), length, packed[from]);
        else
            std::copy_n(packed.begin() + ptrdiff_t(from), length, out.begin() + ptrdiff_t(to));
    }
    if (from != to)
        return false;
    std::copy_n(packed.begin(), to, out.begin());
    return true;
}

// They follow the message the unpacking code ends with: for each of 16
// segments, 64 KB apart, how many, and the offset of each.
bool readPackedRelocations(std::span<const uint8_t> packer, std::vector<DosProgram::Address> &out) {
    constexpr std::string_view kMessage = "Packed file is corrupt";
    constexpr uint32_t kLists = 16;
    auto at = std::search(packer.begin(), packer.end(), kMessage.begin(), kMessage.end(),
                          [](uint8_t a, char b) { return a == uint8_t(b); });
    if (at == packer.end())
        return false;
    at += ptrdiff_t(kMessage.size());
    const auto left = [&] { return size_t(packer.end() - at); };
    out.clear();
    for (uint32_t list = 0; list < kLists; ++list) {
        if (left() < 2)
            return false;
        const size_t count = readLE16(&*at);
        at += 2;
        if (left() < count * 2)
            return false;
        for (size_t i = 0; i < count; ++i, at += 2)
            out.push_back({uint16_t(list << 12), readLE16(&*at)});
    }
    return true;
}

} // namespace

Error readDosProgram(std::span<const uint8_t> file, DosProgram &out) {
    if (Error err = readPlain(file, out))
        return err;
    PackHeader header;
    if (findPackHeader(out, header)) {
        const std::span<const uint8_t> image = out.image;
        const size_t end = std::min(header.at + header.size, image.size());
        std::vector<uint8_t> unpacked(header.unpackedSize);
        if (!readPackedRelocations(image.subspan(header.at, end - header.at), out.relocations) ||
            !unpack(image.first(header.at), unpacked))
            return damaged();
        out.image = std::move(unpacked);
        out.entry = header.entry;
        out.stack = header.stack;
        out.packed = true;
    }
    const auto outside = [&](DosProgram::Address a) { return size_t(a.place()) + 2 > out.image.size(); };
    return outside(out.entry) || std::ranges::any_of(out.relocations, outside) ? damaged() : Error::success();
}

} // namespace reluva
