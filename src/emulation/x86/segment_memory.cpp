// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/segment_memory.h"

#include <algorithm>

namespace reluva::x86 {

namespace {

constexpr uint32_t kUnit = 32;
constexpr uint32_t kTile = 0x10000; // what one selector reaches with 16 bits

uint32_t rounded(uint32_t size) {
    return std::max((size + kUnit - 1) / kUnit * kUnit, kUnit);
}

uint32_t tiles(uint32_t size) {
    return (size + kTile - 1) / kTile;
}

} // namespace

uint16_t SegmentMemory::allocate(uint32_t size, bool code) {
    if (size > _cpu.memory().size())
        return 0;
    size = rounded(size);
    const uint32_t base = findGap(size);
    if (base == kNoRoom)
        return 0;
    const uint16_t selector = _cpu.allocateSelectors(tiles(size));
    if (!selector)
        return 0;
    std::fill_n(_cpu.memory().begin() + base, size, uint8_t(0));
    _blocks[base] = {.size = size, .selector = selector};
    describe(base, _blocks[base], code);
    return selector;
}

// The first gap it fits in.
uint32_t SegmentMemory::findGap(uint32_t size) const {
    uint32_t base = 0;
    for (const auto &[at, block] : _blocks) {
        if (at - base >= size)
            return base;
        base = at + block.size;
    }
    return size <= _cpu.memory().size() - base ? base : kNoRoom;
}

void SegmentMemory::describe(uint32_t base, const Block &block, bool code) {
    for (uint32_t i = 0; i < tiles(block.size); ++i)
        _cpu.setDescriptor(uint16_t(block.selector + i * 8), {.base = base + i * kTile,
                                                              .limit = block.size - i * kTile - 1,
                                                              .present = true,
                                                              .code = code,
                                                              .writable = !code});
}

uint16_t SegmentMemory::resize(uint16_t selector, uint32_t size) {
    const uint32_t old = this->size(selector);
    if (!old || size > _cpu.memory().size())
        return 0;
    size = rounded(size);
    const uint32_t base = _cpu.descriptor(selector).base;
    const bool code = _cpu.descriptor(selector).code;
    const uint32_t had = tiles(old);
    const uint32_t needs = tiles(size);
    const uint16_t first = needs > had ? _cpu.allocateSelectors(needs) : selector;
    if (!first)
        return 0;
    const auto next = _blocks.upper_bound(base);
    const uint32_t end = next != _blocks.end() ? next->first : uint32_t(_cpu.memory().size());
    uint32_t to = base;
    if (size > end - base) {
        to = findGap(size);
        if (to == kNoRoom) {
            if (first != selector)
                _cpu.freeSelectors(first, needs);
            return 0;
        }
        std::copy_n(_cpu.memory().begin() + base, old, _cpu.memory().begin() + to);
    }
    if (size > old)
        std::fill_n(_cpu.memory().begin() + to + old, size - old, uint8_t(0));
    _blocks.erase(base);
    _blocks[to] = {.size = size, .selector = first};
    describe(to, _blocks[to], code);
    if (first != selector)
        _cpu.freeSelectors(selector, had);
    else if (needs < had)
        _cpu.freeSelectors(uint16_t(selector + needs * 8), had - needs);
    return first;
}

uint32_t SegmentMemory::freeBytes() const {
    auto free = uint32_t(_cpu.memory().size());
    for (const auto &[at, block] : _blocks)
        free -= block.size;
    return free;
}

uint32_t SegmentMemory::largestFree() const {
    uint32_t base = 0;
    uint32_t largest = 0;
    for (const auto &[at, block] : _blocks) {
        largest = std::max(largest, at - base);
        base = at + block.size;
    }
    return std::max(largest, uint32_t(_cpu.memory().size()) - base);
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
