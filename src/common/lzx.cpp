// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Laid out as Microsoft's published LZX format and [MS-PATCH] have it,
// where the two differ as the patches' cabinets show: see docs/common/lzx.md.

#include "common/lzx.h"

#include "common/bytes.h"

#include <algorithm>
#include <utility>

namespace reluva {

namespace {

constexpr size_t kChars = 256;
constexpr size_t kLengthElements = 249;
constexpr size_t kAlignedElements = 8;
constexpr size_t kPretreeElements = 20;
constexpr int kLongestCode = 16;
constexpr uint32_t kLongestBlock = (1u << 24) - 1;
// Calls aren't translated after a folder's first gigabyte.
constexpr uint32_t kTranslatedFrames = 32768;

enum BlockType { kVerbatim = 1, kAligned = 2, kUncompressed = 3 };

// The bits after a position slot's base: none for the first four, then
// one more every two slots, at most 17.
constexpr int footerBits(size_t slot) {
    return slot < 4 ? 0 : std::min(int(slot - 2) / 2, 17);
}

// Enough slots for a 2 MB window.
constexpr size_t kMostSlots = 50;

constexpr std::array<uint32_t, kMostSlots + 1> kSlotBase = [] {
    std::array<uint32_t, kMostSlots + 1> base{};
    for (size_t s = 0; s < kMostSlots; ++s)
        base[s + 1] = base[s] + (1u << footerBits(s));
    return base;
}();

// The slots it takes to reach every offset in the window: 50 for 2 MB, as
// [MS-PATCH] has it (the cabinet format's table gives 42, which the
// patches' cabinets don't decode with).
size_t positionSlots(int windowBits) {
    size_t slots = 0;
    while (kSlotBase[slots] < (1u << windowBits))
        ++slots;
    return slots;
}

} // namespace

void LzxDecoder::Bits::fill() {
    while (count <= 48) {
        uint64_t word = 0;
        if (at < size)
            word = data[at];
        if (at + 1 < size)
            word |= uint64_t(data[at + 1]) << 8;
        at += 2;
        buffer |= word << (48 - count);
        count += 16;
    }
}

uint32_t LzxDecoder::Bits::read(int n) {
    if (n == 0)
        return 0;
    fill();
    const auto v = uint32_t(buffer >> (64 - n));
    buffer <<= n;
    count -= n;
    return v;
}

LzxDecoder::LzxDecoder(int windowBits) : _windowBits(windowBits) {
    if (valid()) {
        _mainElements = kChars + 8 * positionSlots(windowBits);
        _window.assign(size_t(1) << windowBits, 0);
    }
    reset();
}

void LzxDecoder::reset() {
    _total = 0;
    _frames = 0;
    _started = false;
    _callsTranslated = false;
    _translationSize = 0;
    _repeated = {1, 1, 1};
    _blockType = 0;
    _blockSize = 0;
    _blockLeft = 0;
    _mainLengths.assign(_mainElements, 0);
    _lengthLengths.fill(0);
    _main = {};
    _length = {};
    _aligned = {};
    _matchLeft = 0;
    _matchOffset = 0;
}

bool LzxDecoder::build(Huffman &h, const uint8_t *lengths, size_t n) {
    h.count.fill(0);
    for (size_t i = 0; i < n; ++i)
        ++h.count[lengths[i]];
    h.count[0] = 0;
    // No more codes of a length than there's room for. A tree with room
    // left decodes until a code it hasn't is met.
    int left = 1;
    for (int len = 1; len <= kLongestCode; ++len) {
        left = (left << 1) - h.count[size_t(len)];
        if (left < 0)
            return false;
    }
    std::array<uint16_t, kLongestCode + 2> offsets{};
    for (int len = 1; len <= kLongestCode; ++len)
        offsets[size_t(len + 1)] = uint16_t(offsets[size_t(len)] + h.count[size_t(len)]);
    h.symbols.assign(offsets[kLongestCode + 1], 0);
    for (size_t i = 0; i < n; ++i)
        if (lengths[i])
            h.symbols[offsets[lengths[i]]++] = uint16_t(i);
    return true;
}

int LzxDecoder::decode(Bits &bits, const Huffman &h) {
    // Codes of each length follow the shorter ones', highest bit first.
    int code = 0;
    int first = 0;
    int index = 0;
    for (int len = 1; len <= kLongestCode; ++len) {
        code |= int(bits.read(1));
        const int count = h.count[size_t(len)];
        if (code - first < count)
            return h.symbols[size_t(index + code - first)];
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    return -1;
}

Error LzxDecoder::readHeader(Bits &bits) {
    _callsTranslated = bits.read(1) != 0;
    if (_callsTranslated) {
        const uint32_t high = bits.read(16);
        _translationSize = int32_t(high << 16 | bits.read(16));
    }
    _started = true;
    return Error::success();
}

Error LzxDecoder::readLengths(Bits &bits, uint8_t *lengths, size_t first, size_t last) {
    std::array<uint8_t, kPretreeElements> pre{};
    for (uint8_t &l : pre)
        l = uint8_t(bits.read(4));
    Huffman pretree;
    if (!build(pretree, pre.data(), pre.size()))
        return Error::fail("An LZX block's trees are damaged");
    // A length is given as the change from the last tree's, mod 17: taken
    // off it, as [MS-PATCH] has it, not added as the cabinet format's has it.
    const auto changed = [&](size_t x, int code) { return uint8_t((lengths[x] + 17 - code) % 17); };
    for (size_t x = first; x < last;) {
        const int code = decode(bits, pretree);
        size_t run = 1;
        uint8_t value = 0;
        if (code < 0) {
            return Error::fail("An LZX block's trees are damaged");
        } else if (code <= 16) {
            value = changed(x, code);
        } else if (code == 17) {
            run = 4 + bits.read(4);
        } else if (code == 18) {
            run = 20 + bits.read(5);
        } else {
            run = 4 + bits.read(1);
            const int same = decode(bits, pretree);
            if (same < 0 || same > 16)
                return Error::fail("An LZX block's trees are damaged");
            value = changed(x, same);
        }
        if (run > last - x)
            return Error::fail("An LZX block's trees are damaged");
        std::fill(lengths + x, lengths + x + run, value);
        x += run;
    }
    return Error::success();
}

Error LzxDecoder::readBlockHeader(Bits &bits) {
    _blockType = int(bits.read(3));
    _blockSize = bits.read(24);
    _blockLeft = _blockSize;
    if (_blockSize == 0 || _blockSize > kLongestBlock)
        return Error::fail("An LZX block is damaged");
    if (_blockType == kVerbatim || _blockType == kAligned) {
        std::array<uint8_t, kAlignedElements> aligned{};
        const auto readAligned = [&] {
            for (uint8_t &l : aligned)
                l = uint8_t(bits.read(3));
            return build(_aligned, aligned.data(), aligned.size());
        };
        // The aligned offset tree first, as [MS-PATCH] has it, not after
        // the main tree as the cabinet format's does.
        if (_blockType == kAligned && !readAligned())
            return Error::fail("An LZX block's trees are damaged");
        if (Error e = readLengths(bits, _mainLengths.data(), 0, kChars))
            return e;
        if (Error e = readLengths(bits, _mainLengths.data(), kChars, _mainElements))
            return e;
        if (Error e = readLengths(bits, _lengthLengths.data(), 0, kLengthElements))
            return e;
        if (!build(_main, _mainLengths.data(), _mainElements) ||
            !build(_length, _lengthLengths.data(), kLengthElements))
            return Error::fail("An LZX block's trees are damaged");
        return Error::success();
    }
    if (_blockType != kUncompressed)
        return Error::fail("An LZX block is of no type LZX has");
    // Bytes from here: 1 to 16 bits dropped to the next word, a whole
    // word when the bits are at one's start (published; not met in the
    // patches' cabinets).
    bits.fill();
    bits.read(bits.count % 16 ? bits.count % 16 : 16);
    size_t at = bits.bytePosition();
    if (at + 12 > bits.size)
        return Error::fail("An LZX block is cut short");
    for (uint32_t &r : _repeated) {
        r = readLE32(bits.data + at);
        at += 4;
    }
    bits.at = at;
    bits.buffer = 0;
    bits.count = 0;
    return Error::success();
}

void LzxDecoder::copyMatch(size_t n) {
    const size_t mask = _window.size() - 1;
    for (size_t i = 0; i < n; ++i, ++_total)
        _window[size_t(_total) & mask] = _window[size_t(_total - _matchOffset) & mask];
    _matchLeft -= n;
}

Error LzxDecoder::decodeMatch(Bits &bits, int element) {
    const int header = (element - int(kChars)) & 7;
    const size_t slot = size_t(element - int(kChars)) >> 3;
    size_t length = size_t(header) + 2;
    if (header == 7) {
        const int footer = decode(bits, _length);
        if (footer < 0)
            return Error::fail("An LZX block is damaged");
        length += size_t(footer);
    }
    uint32_t offset = 0;
    if (slot < 3) {
        offset = _repeated[slot];
        std::swap(_repeated[0], _repeated[slot]);
    } else {
        const int extra = footerBits(slot);
        uint32_t formatted = kSlotBase[slot];
        // Aligned bits from 3 footer bits up, as [MS-PATCH]'s encoding has
        // it; both documents' decoding says from 4, which the patches'
        // cabinets don't decode with.
        if (_blockType == kAligned && extra >= 3) {
            formatted += bits.read(extra - 3) << 3;
            const int aligned = decode(bits, _aligned);
            if (aligned < 0)
                return Error::fail("An LZX block is damaged");
            formatted += uint32_t(aligned);
        } else {
            formatted += bits.read(extra);
        }
        offset = formatted - 2;
        _repeated = {offset, _repeated[0], _repeated[1]};
    }
    if (offset == 0 || offset > _total || offset >= _window.size() || length > _blockLeft)
        return Error::fail("An LZX block is damaged");
    _matchLeft = length;
    _matchOffset = offset;
    _blockLeft -= uint32_t(length);
    return Error::success();
}

void LzxDecoder::translateCalls(uint8_t *out, size_t size, uint64_t start) const {
    // A frame's last 10 bytes aren't looked at, as [MS-PATCH] has it: the
    // cabinet format's 6 leaves Legacy.exe of patch 1.1 wrong.
    constexpr size_t kTail = 10;
    if (size <= kTail)
        return;
    for (size_t i = 0; i < size - kTail; ++i) {
        if (out[i] != 0xe8)
            continue;
        const auto at = int32_t(start + i);
        const auto value = int32_t(readLE32(out + i + 1));
        if (value >= -at && value < _translationSize) {
            const int32_t relative = value >= 0 ? value - at : value + _translationSize;
            writeLE32(out + i + 1, uint32_t(relative));
        }
        i += 4;
    }
}

Error LzxDecoder::frame(const uint8_t *in, size_t inSize, uint8_t *out, size_t size) {
    if (!valid())
        return Error::fail("An LZX folder's window is of a size LZX hasn't");
    // Only a folder's last frame is short of a whole one, so that each
    // lies whole in the window.
    if (size == 0 || size > kFrameSize || _total % kFrameSize != 0)
        return Error::fail("An LZX frame is damaged");
    Bits bits{in, inSize};
    if (!_started)
        if (Error e = readHeader(bits))
            return e;
    const uint64_t start = _total;
    const size_t mask = _window.size() - 1;
    while (_total - start < size) {
        const size_t room = size_t(size - (_total - start));
        // A match may run on into the next frame, though both documents
        // say none does: the patches' cabinets have 211.
        if (_matchLeft) {
            copyMatch(std::min(_matchLeft, room));
            continue;
        }
        if (_blockLeft == 0) {
            if (Error e = readBlockHeader(bits))
                return e;
            continue;
        }
        if (_blockType == kUncompressed) {
            const size_t n = std::min<size_t>(_blockLeft, room);
            if (bits.at + n > inSize)
                return Error::fail("An LZX block is cut short");
            for (size_t i = 0; i < n; ++i)
                _window[size_t(_total++) & mask] = in[bits.at + i];
            bits.at += n;
            _blockLeft -= uint32_t(n);
            // An odd block is padded to a word ([MS-PATCH]; patch 1.2's
            // cabinet has one): within the frame, if it goes on.
            if (_blockLeft == 0 && (_blockSize & 1) && bits.at < inSize)
                ++bits.at;
            continue;
        }
        const int element = decode(bits, _main);
        if (element < 0)
            return Error::fail("An LZX block is damaged");
        if (element < int(kChars)) {
            _window[size_t(_total++) & mask] = uint8_t(element);
            --_blockLeft;
        } else if (Error e = decodeMatch(bits, element)) {
            return e;
        }
    }
    if (bits.bytePosition() > inSize)
        return Error::fail("An LZX frame is cut short");
    std::copy_n(_window.begin() + std::ptrdiff_t(start & mask), size, out);
    if (_callsTranslated && _frames < kTranslatedFrames)
        translateCalls(out, size, start);
    ++_frames;
    return Error::success();
}

} // namespace reluva
