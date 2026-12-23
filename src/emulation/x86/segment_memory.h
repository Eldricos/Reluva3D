// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu16.h"

#include <cstdint>
#include <map>

namespace reluva::x86 {

/**
 * Hands out a 16-bit processor's memory in blocks, each with selectors of
 * its own: what a 16-bit program's segments and global heap are made of
 * (docs/common/x86/ne-loader.md).
 */
class SegmentMemory {
public:
    /** All of `cpu`'s memory, which nothing else may hand out. It has to outlive this. */
    explicit SegmentMemory(Cpu16 &cpu) : _cpu(cpu) {}

    /**
     * A block of zeros. One of more than 64 KB has a selector for each
     * 64 KB, one after another 8 apart, and each reaches to the block's end.
     * @param code To run it; the program can't write to it then.
     * @return Its first selector; 0 if there's no room.
     */
    uint16_t allocate(uint32_t size, bool code = false);
    /**
     * Makes a block larger or smaller, which may move it: its selectors
     * then stand for where it is now. New bytes are zeros.
     * @return Its first selector, which changes only if it needs more of
     *     them than it has; 0, changing nothing, if there's no room.
     */
    uint16_t resize(uint16_t selector, uint32_t size);
    /** Gives a block back; false if `selector` isn't a block's first. */
    bool free(uint16_t selector);
    /** A block's size, which is rounded up; 0 if `selector` isn't a block's first. */
    uint32_t size(uint16_t selector) const;
    /** The bytes free: in all, and in the largest gap. */
    ///@{
    uint32_t freeBytes() const;
    uint32_t largestFree() const;
    ///@}

private:
    struct Block {
        uint32_t size = 0;
        uint16_t selector = 0;
    };

    static constexpr uint32_t kNoRoom = ~0u;
    uint32_t findGap(uint32_t size) const;
    void describe(uint32_t base, const Block &block, bool code);

    Cpu16 &_cpu;
    std::map<uint32_t, Block> _blocks; // by where they are
};

} // namespace reluva::x86
