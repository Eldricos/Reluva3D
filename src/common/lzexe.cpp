// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/lzexe.h"

#include "common/bytes.h"

#include <algorithm>
#include <string_view>

namespace reluva {

namespace {

constexpr std::string_view kMark = "LZ91";
constexpr size_t kMarkAt = 28;
constexpr size_t kHeaderSizeAt = 8; // in paragraphs of 16 bytes
constexpr size_t kUnpackerAt = 22;  // the segment the program starts in, which is LZEXE's own
constexpr size_t kPackedSizeAt = 8; // in that segment: paragraphs of packed data, right before it
constexpr size_t kParagraph = 16;

/** The packed data: bits, from words read as they run out, with the bytes in between. */
class PackedReader {
public:
    explicit PackedReader(std::span<const uint8_t> data) : _data(data) { refill(); }

    /** Whether the data ended before what was asked of it. */
    bool overrun() const { return _overrun; }

    uint8_t byte() {
        if (_at >= _data.size()) {
            _overrun = true;
            return 0;
        }
        return _data[_at++];
    }

    bool bit() {
        const bool set = _bits & 1;
        _bits = uint16_t(_bits >> 1);
        // The next word is read with the last bit of this one, not when its first is wanted.
        if (--_left == 0)
            refill();
        return set;
    }

private:
    void refill() {
        const uint8_t low = byte();
        const uint8_t high = byte();
        _bits = uint16_t(low | high << 8);
        _left = 16;
    }

    std::span<const uint8_t> _data;
    size_t _at = 0;
    uint16_t _bits = 0;
    int _left = 0;
    bool _overrun = false;
};

} // namespace

bool isLzexe(std::span<const uint8_t> file) {
    return file.size() >= kMarkAt + kMark.size() && file[0] == 'M' && file[1] == 'Z' &&
           std::equal(kMark.begin(), kMark.end(), file.begin() + kMarkAt);
}

Error unpackLzexe(std::span<const uint8_t> file, std::vector<uint8_t> &image, size_t maxSize) {
    if (!isLzexe(file))
        return Error::fail("isn't packed by LZEXE 0.91");
    const size_t unpacker = (size_t(readLE16(&file[kHeaderSizeAt])) + readLE16(&file[kUnpackerAt])) * kParagraph;
    if (unpacker + kPackedSizeAt + 2 > file.size())
        return Error::fail("ends before its unpacker");
    const size_t packed = size_t(readLE16(&file[unpacker + kPackedSizeAt])) * kParagraph;
    if (packed > unpacker)
        return Error::fail("says more is packed than it holds");

    PackedReader in(file.subspan(unpacker - packed, packed));
    image.clear();
    while (!in.overrun() && image.size() <= maxSize) {
        if (in.bit()) {
            image.push_back(in.byte());
            continue;
        }
        size_t length = 0;
        size_t distance = 0;
        if (in.bit()) {
            const uint8_t low = in.byte();
            const uint8_t high = in.byte();
            distance = 0x2000 - size_t(low | (high & 0xf8) << 5);
            length = size_t(high & 7) + 2;
            if (length == 2) {
                const uint8_t more = in.byte();
                if (more == 0)
                    return in.overrun() ? Error::fail("ends inside its packed data") : Error::success();
                if (more == 1) // only for the unpacker, which then moves on to another segment
                    continue;
                length = size_t(more) + 1;
            }
        } else {
            const size_t high = in.bit();
            const size_t low = in.bit();
            length = high * 2 + low + 2;
            distance = 0x100 - size_t(in.byte());
        }
        if (distance > image.size())
            return Error::fail("copies from before its start");
        for (; length > 0; --length)
            image.push_back(image[image.size() - distance]);
    }
    return Error::fail(in.overrun() ? "ends inside its packed data" : "is larger than expected");
}

} // namespace reluva
