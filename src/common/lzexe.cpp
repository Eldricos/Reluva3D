// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/lzexe.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstddef>

namespace reluva {

namespace {

constexpr size_t kParagraph = 16;
constexpr size_t kPage = 512;
constexpr size_t kMostImage = 1u << 20; // all a real-mode program can address

// An MZ header's words, by their places in the file.
constexpr size_t kLastPageBytes = 0x02;
constexpr size_t kPages = 0x04;
constexpr size_t kRelocationCount = 0x06;
constexpr size_t kHeaderParagraphs = 0x08;
constexpr size_t kLeastMemory = 0x0a;
constexpr size_t kMostMemory = 0x0c;
constexpr size_t kStackSegment = 0x0e;
constexpr size_t kStackOffset = 0x10;
constexpr size_t kEntryOffset = 0x14;
constexpr size_t kEntrySegment = 0x16;
constexpr size_t kRelocationTable = 0x18;
constexpr size_t kHeaderSize = 0x1c;
constexpr size_t kSignature = 0x1c; // LZEXE's, after the header

// The unpacker's own segment: seven words, the code from 0x0e, the
// relocations from 0x158.
constexpr size_t kInfoSize = 0x0e;
constexpr size_t kRelocationSpans = 0x158;

// Bytes read in order; those past the end are 0, and `ended` is set.
struct Input {
    std::span<const uint8_t> data;
    size_t at = 0;
    bool ended = false;

    uint8_t byte() {
        if (at < data.size())
            return data[at++];
        ended = true;
        return 0;
    }
    uint16_t word() {
        const uint8_t low = byte();
        return uint16_t(low | byte() << 8);
    }
};

// The bits that say what comes next, 16 at a time from among the bytes they
// speak of: the next 16 are taken as soon as the last is used (0x6c).
class Bits {
public:
    explicit Bits(Input &in) : _in(in), _word(in.word()) {}

    uint32_t next() {
        const uint32_t bit = _word & 1u;
        _word = uint16_t(_word >> 1);
        if (--_left == 0) {
            _word = _in.word();
            _left = 16;
        }
        return bit;
    }

private:
    Input &_in;
    uint16_t _word;
    int _left = 16;
};

bool unpackImage(std::span<const uint8_t> packed, size_t limit, std::vector<uint8_t> &out) {
    Input in{packed};
    Bits bits(in);
    while (!in.ended) {
        if (bits.next()) {
            if (out.size() >= limit)
                return false;
            out.push_back(in.byte());
            continue;
        }
        size_t length = 0;
        size_t back = 0;
        if (!bits.next()) { // up to 5 bytes from the last 256 (0x86)
            length = bits.next() << 1;
            length = (length | bits.next()) + 2;
            back = 0x100 - size_t(in.byte());
        } else { // from the last 8192 (0xa8)
            const uint8_t low = in.byte();
            const uint8_t high = in.byte();
            back = 0x2000 - (size_t(high >> 3) << 8 | low);
            length = size_t(high & 7) + 2;
            if (length == 2) {
                const uint8_t longer = in.byte();
                if (longer == 0)
                    return !in.ended;
                // Not a copy: where the unpacker moves its segments on (0xd1).
                if (longer == 1)
                    continue;
                length = size_t(longer) + 1;
            }
        }
        if (back > out.size() || length > limit - out.size())
            return false;
        for (size_t i = 0; i < length; ++i)
            out.push_back(out[out.size() - back]);
    }
    return false;
}

// Each place is a span on from the last: a byte, or after a 0 a word, of
// which 0 only moves 0xfff paragraphs on and 1 ends the list (0x109).
bool unpackRelocations(std::span<const uint8_t> spans, size_t imageSize, std::vector<DosAddress> &out) {
    Input in{spans};
    size_t at = 0;
    while (true) {
        size_t span = in.byte();
        if (span == 0) {
            span = in.word();
            if (in.ended)
                return false;
            if (span == 1)
                return true;
            if (span == 0) {
                at += 0xfff * kParagraph;
                continue;
            }
        }
        at += span;
        if (in.ended || at + 2 > imageSize)
            return false;
        out.push_back({uint16_t(at / kParagraph), uint16_t(at % kParagraph)});
    }
}

} // namespace

bool isLzexe(std::span<const uint8_t> file) {
    constexpr uint8_t kLz91[] = {'L', 'Z', '9', '1'};
    return file.size() >= kSignature + sizeof(kLz91) && file[0] == 'M' && file[1] == 'Z' &&
           std::equal(std::begin(kLz91), std::end(kLz91), file.begin() + kSignature);
}

Error unpackLzexe(std::span<const uint8_t> file, DosProgram &out) {
    if (!isLzexe(file))
        return Error::fail("isn't a program packed by LZEXE 0.91");
    const auto damaged = [] { return Error::fail("is a packed program, damaged or cut short"); };
    const size_t header = readLE16(&file[kHeaderParagraphs]) * kParagraph;
    const size_t unpacker = header + readLE16(&file[kEntrySegment]) * kParagraph;
    if (unpacker + kInfoSize > file.size())
        return damaged();
    const auto info = [&](size_t index) { return readLE16(&file[unpacker + index * 2]); };
    const size_t packedSize = info(4) * kParagraph;
    // By how much the unpacker moves itself up, to unpack below where it was: what's unpacked can't be longer.
    const size_t growth = info(5) * kParagraph;
    const size_t unpackerSize = info(6);
    if (packedSize > unpacker - header || packedSize + growth > kMostImage || unpackerSize < kRelocationSpans ||
        unpacker + unpackerSize > file.size())
        return damaged();

    out = {};
    out.entry = {info(1), info(0)};
    out.stack = {info(3), info(2)};
    if (!unpackImage(file.subspan(unpacker - packedSize, packedSize), packedSize + growth, out.image) ||
        !unpackRelocations(file.subspan(unpacker + kRelocationSpans, unpackerSize - kRelocationSpans), out.image.size(),
                           out.relocations))
        return damaged();
    // As much memory in all as the packed program asks for.
    const auto paragraphs = [](size_t bytes) { return (bytes + kParagraph - 1) / kParagraph; };
    const size_t memory = paragraphs(unpacker + unpackerSize - header) + readLE16(&file[kLeastMemory]);
    const size_t image = paragraphs(out.image.size());
    out.extraParagraphs = uint16_t(std::min<size_t>(memory > image ? memory - image : 0, 0xffff));
    return Error::success();
}

std::vector<uint8_t> writeDosProgram(const DosProgram &program) {
    const size_t header = (kHeaderSize + program.relocations.size() * 4 + kPage - 1) / kPage * kPage;
    const size_t size = header + program.image.size();
    std::vector<uint8_t> file(header);
    const auto put = [&](size_t at, size_t value) { writeLE16(&file[at], uint16_t(value)); };
    file[0] = 'M';
    file[1] = 'Z';
    put(kLastPageBytes, size % kPage);
    put(kPages, (size + kPage - 1) / kPage);
    put(kRelocationCount, program.relocations.size());
    put(kHeaderParagraphs, header / kParagraph);
    put(kLeastMemory, program.extraParagraphs);
    put(kMostMemory, 0xffff);
    put(kStackSegment, program.stack.segment);
    put(kStackOffset, program.stack.offset);
    put(kEntryOffset, program.entry.offset);
    put(kEntrySegment, program.entry.segment);
    put(kRelocationTable, kHeaderSize);
    size_t at = kHeaderSize;
    for (const DosAddress &place : program.relocations) {
        put(at, place.offset);
        put(at + 2, place.segment);
        at += 4;
    }
    file.insert(file.end(), program.image.begin(), program.image.end());
    return file;
}

} // namespace reluva
