// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/segment_memory.h"

#include <algorithm>

namespace reluva::x86 {

namespace {

constexpr uint32_t kUnit = 32;
constexpr uint32_t kTile = 0x10000; // what one selector reaches with 16 bits

uint32_t tiles(uint32_t size) {
    return (size + kTile - 1) / kTile;
}

} // namespace

uint16_t SegmentMemory::allocate(uint32_t size, bool code) {
    const size_t memory = _cpu.memory().size();
    if (size > memory)
        return 0;
    size = std::max((size + kUnit - 1) / kUnit * kUnit, kUnit);
    // The first gap it fits in.
    uint32_t base = 0;
    for (const auto &[at, block] : _blocks) {
        if (at - base >= size)
            break;
        base = at + block.size;
    }
    if (size > memory - base)
        return 0;
    const uint32_t count = tiles(size);
    const uint16_t selector = _cpu.allocateSelectors(count);
    if (!selector)
        return 0;
    std::fill_n(_cpu.memory().begin() + base, size, uint8_t(0));
    for (uint32_t i = 0; i < count; ++i)
        _cpu.setDescriptor(uint16_t(selector + i * 8), {.base = base + i * kTile,
                                                        .limit = size - i * kTile - 1,
                                                        .present = true,
                                                        .code = code,
                                                        .writable = !code});
    _blocks[base] = {.size = size, .selector = selector};
    return selector;
}

bool SegmentMemory::free(uint16_t selector) {
    const uint32_t blockSize = size(selector);
    if (!blockSize)
        return false;
    _blocks.erase(_cpu.descriptor(selector).base);
    _cpu.freeSelectors(selector, tiles(blockSize));
    return true;
}

uint32_t SegmentMemory::size(uint16_t selector) const {
    const Cpu16::Descriptor &d = _cpu.descriptor(selector);
    const auto it = d.present ? _blocks.find(d.base) : _blocks.end();
    return it != _blocks.end() && it->second.selector == selector ? it->second.size : 0;
}

} // namespace reluva::x86
