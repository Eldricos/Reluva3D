// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// LZX, as Microsoft's cabinets pack a folder with it. See docs/common/lzx.md.

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva {

/**
 * Unpacks a cabinet folder packed with LZX, one frame (a data block of
 * the cabinet) at a time, as Microsoft's published LZX format lays it
 * out: matches and literals coded with Huffman trees that each block
 * gives as changes to the block before's, copied from a window that runs
 * on from frame to frame through the folder, and x86 calls made relative
 * again where the folder's header asks for it.
 */
class LzxDecoder {
public:
    /** A frame's bytes unpacked: every frame's but a folder's last. */
    static constexpr size_t kFrameSize = 32768;

    /** @param windowBits The window's size as a power of two, 15 to 21: a cabinet folder's type's bits 8 to 12. */
    explicit LzxDecoder(int windowBits);

    /** Whether the window's size is one LZX has; a decoder with another fails every frame. */
    bool valid() const { return _windowBits >= 15 && _windowBits <= 21; }
    /** Back to the start of a folder. */
    void reset();
    /**
     * The folder's next frame: `in`, a data block's packed bytes, unpacked
     * into `size` bytes at `out` (kFrameSize but for the folder's last
     * frame). After a failure, only reset() goes on.
     */
    Error frame(const uint8_t *in, size_t inSize, uint8_t *out, size_t size);

private:
    // The bits of one frame: 16-bit little-endian words, each read from its
    // highest bit down.
    struct Bits {
        const uint8_t *data = nullptr;
        size_t size = 0;
        size_t at = 0; // the next word's byte
        uint64_t buffer = 0;
        int count = 0;

        void fill();
        uint32_t read(int n);
        // Where the next unread byte is once the bits are put back to a
        // word's start.
        size_t bytePosition() const { return at - size_t(count / 8); }
    };

    // A canonical Huffman code, decoded a bit at a time against the count
    // of codes of each length.
    struct Huffman {
        std::array<uint16_t, 17> count{};
        std::vector<uint16_t> symbols;
    };

    static bool build(Huffman &h, const uint8_t *lengths, size_t n);
    static int decode(Bits &bits, const Huffman &h);

    Error readHeader(Bits &bits);
    Error readBlockHeader(Bits &bits);
    Error readLengths(Bits &bits, uint8_t *lengths, size_t first, size_t last);
    Error decodeMatch(Bits &bits, int element);
    void copyMatch(size_t n);
    void translateCalls(uint8_t *out, size_t size, uint64_t start) const;

    int _windowBits;
    size_t _mainElements = 0;
    std::vector<uint8_t> _window;
    uint64_t _total = 0; // bytes unpacked in the folder so far
    uint32_t _frames = 0;
    bool _started = false;
    bool _callsTranslated = false;
    int32_t _translationSize = 0;
    std::array<uint32_t, 3> _repeated{};

    int _blockType = 0;
    uint32_t _blockSize = 0;
    uint32_t _blockLeft = 0;
    // The trees' lengths, kept as the next block's trees are given as changes to them.
    std::vector<uint8_t> _mainLengths;
    std::array<uint8_t, 249> _lengthLengths{};
    Huffman _main;
    Huffman _length;
    Huffman _aligned;
    // A match the frame ended inside, to go on with in the next.
    size_t _matchLeft = 0;
    uint32_t _matchOffset = 0;
};

} // namespace reluva
