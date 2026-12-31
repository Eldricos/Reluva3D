// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// KERNEL's global and local heaps. Movable blocks aren't moved to make room,
// nor discardable ones discarded: a program can't count on either.

#include "emulation/x86/win16.h"

#include <algorithm>
#include <iterator>

namespace reluva::x86 {

namespace {

constexpr uint16_t kDiscarded = 0x4000; // in GlobalFlags and LocalFlags
constexpr uint16_t kLocalUnit = 4;
constexpr uint32_t kSegmentEnd = 0xfffe;

} // namespace

// The global heap.

uint16_t Win16Process::globalAlloc(uint32_t size, uint16_t flags) {
    const uint16_t handle = _memory.allocate(size);
    // One of no bytes is for giving some to later.
    if (handle)
        _globals[handle] = {.flags = flags, .locks = 0, .discarded = !size};
    return handle;
}

uint32_t Win16Process::globalSize(uint16_t handle) const {
    const auto it = _globals.find(handle);
    return it != _globals.end() && !it->second.discarded ? _memory.size(handle) : 0;
}

bool Win16Process::globalFree(uint16_t handle) {
    _resources.erase(handle);
    return _globals.erase(handle) && _memory.free(handle);
}

uint16_t Win16Process::globalRealloc(uint16_t handle, uint32_t size, uint16_t flags) {
    const auto it = _globals.find(handle);
    if (it == _globals.end())
        return 0;
    GlobalBlock block = it->second;
    if (flags & kModify) {
        it->second.flags = flags & ~kModify;
        return handle;
    }
    if (!size && block.locks)
        return 0;
    const uint16_t now = _memory.resize(handle, size);
    if (!now)
        return 0;
    block.discarded = !size;
    _globals.erase(it);
    _globals[now] = block;
    return now;
}

void Win16Process::provideMemory() {
    const auto find = [this](uint16_t handle) {
        const auto it = _globals.find(handle);
        return it != _globals.end() ? &it->second : nullptr;
    };
    // Memory that wasn't allocated so, such as the program's own data, may be locked too.
    const auto address = [this](uint16_t handle) { return _memory.size(handle) ? farPointer(handle, 0) : 0u; };
    const auto lock = [find, address](const Arguments &a) {
        GlobalBlock *block = find(a.word(0));
        if (block && block->discarded)
            return 0u;
        if (block && block->locks < 0xff)
            ++block->locks;
        return address(a.word(0));
    };
    // Whether it's still locked.
    const auto unlock = [find](const Arguments &a) {
        GlobalBlock *block = find(a.word(0));
        if (block && block->locks)
            --block->locks;
        return block && block->locks ? 1u : 0u;
    };
    provide("KERNEL", 15, "GlobalAlloc", {2, 4},
            [this](const Arguments &a) { return globalAlloc(a.dword(1), a.word(0)); });
    provide("KERNEL", 16, "GlobalReAlloc", {2, 4, 2},
            [this](const Arguments &a) { return globalRealloc(a.word(0), a.dword(1), a.word(2)); });
    provide("KERNEL", 17, "GlobalFree", {2},
            [this](const Arguments &a) { return !a.word(0) || globalFree(a.word(0)) ? 0u : a.word(0); });
    provide("KERNEL", 18, "GlobalLock", {2}, lock);
    provide("KERNEL", 19, "GlobalUnlock", {2}, unlock);
    provide("KERNEL", 111, "GlobalWire", {2}, lock);
    provide("KERNEL", 112, "GlobalUnWire", {2}, unlock);
    provide("KERNEL", 20, "GlobalSize", {2}, [this](const Arguments &a) { return globalSize(a.word(0)); });
    provide("KERNEL", 22, "GlobalFlags", {2}, [find](const Arguments &a) {
        const GlobalBlock *block = find(a.word(0));
        return block ? uint32_t(block->locks | (block->flags & kDiscardable) | (block->discarded ? kDiscarded : 0u))
                     : 0u;
    });
    provide("KERNEL", 25, "GlobalCompact", {4}, [this](const Arguments &) { return _memory.largestFree(); });
    provide("KERNEL", 169, "GetFreeSpace", {2}, [this](const Arguments &) { return _memory.freeBytes(); });
    provide("KERNEL", 164, "GlobalLRUNewest", {2}, [](const Arguments &a) { return a.word(0); });
    provide("KERNEL", 191, "GlobalPageLock", {2}, [](const Arguments &) { return 1u; });
    provide("KERNEL", 192, "GlobalPageUnlock", {2}, [](const Arguments &) { return 0u; });
    // Segments never move here. -1 is the caller's data.
    const auto segment = [this](const Arguments &a) {
        return a.word(0) == 0xffff ? _cpu.segment(Cpu16::DS) : a.word(0);
    };
    provide("KERNEL", 23, "LockSegment", {2}, segment);
    provide("KERNEL", 24, "UnlockSegment", {2}, segment);
}

// Local heaps. What's in one is kept here, not in the segment, where only
// the blocks are, and for each movable block a word that holds its address:
// that word's own address is the handle, as programs that skip LocalLock
// expect.

void Win16Process::localInit(uint16_t segment, uint16_t start, uint16_t end) {
    LocalHeap heap;
    heap.start = uint16_t((start + kLocalUnit - 1) & ~(kLocalUnit - 1));
    heap.end = end;
    _locals[segment] = heap;
}

Win16Process::LocalHeap *Win16Process::localHeap(uint16_t segment) {
    const auto it = _locals.find(segment);
    return it != _locals.end() ? &it->second : nullptr;
}

// The first gap a block fits in; the segment grows if there's none.
uint16_t Win16Process::localPlace(uint16_t segment, LocalHeap &heap, uint16_t size) {
    const uint32_t needs = std::max<uint32_t>((size + kLocalUnit - 1u) / kLocalUnit * kLocalUnit, kLocalUnit);
    uint32_t at = heap.start;
    for (const auto &[start, block] : heap.blocks) {
        if (start - at >= needs)
            break;
        at = uint32_t(start) + block.size;
    }
    if (at + needs > heap.end) {
        if (at + needs > kSegmentEnd || !_memory.resize(segment, at + needs))
            return 0;
        heap.end = std::min(_memory.size(segment), kSegmentEnd);
    }
    heap.blocks[uint16_t(at)].size = uint16_t(needs);
    std::fill_n(_cpu.at(farPointer(segment, uint16_t(at)), needs), needs, uint8_t(0));
    return uint16_t(at);
}

uint16_t Win16Process::localAlloc(uint16_t segment, uint16_t size, uint16_t flags) {
    LocalHeap *heap = localHeap(segment);
    if (!heap)
        return 0;
    const uint16_t handle = flags & kMovable ? localPlace(segment, *heap, 2) : uint16_t(0);
    const uint16_t at = localPlace(segment, *heap, size);
    if (!at || (flags & kMovable && !handle)) {
        heap->blocks.erase(at);
        heap->blocks.erase(handle);
        return 0;
    }
    heap->blocks[at].flags = flags;
    heap->blocks[at].handle = handle;
    if (!handle)
        return at;
    _cpu.write16(farPointer(segment, handle), at);
    return handle;
}

// By its handle, or by its address, which LocalHandle and careless programs give.
std::map<uint16_t, Win16Process::LocalBlock>::iterator Win16Process::localFind(uint16_t segment, LocalHeap &heap,
                                                                               uint16_t handle) {
    auto it = heap.blocks.find(handle);
    if (it == heap.blocks.end())
        return it;
    const auto pointed = heap.blocks.find(_cpu.read16(farPointer(segment, handle)));
    return pointed != heap.blocks.end() && pointed->second.handle == handle ? pointed : it;
}

uint16_t Win16Process::localAddress(uint16_t segment, uint16_t handle) const {
    auto *self = const_cast<Win16Process *>(this);
    LocalHeap *heap = self->localHeap(segment);
    if (!heap)
        return 0;
    const auto it = self->localFind(segment, *heap, handle);
    return it != heap->blocks.end() ? it->first : uint16_t(0);
}

void Win16Process::localRelease(LocalHeap &heap, std::map<uint16_t, LocalBlock>::iterator block) {
    if (block->second.handle)
        heap.blocks.erase(block->second.handle);
    heap.blocks.erase(block);
}

uint16_t Win16Process::localRealloc(uint16_t handle, uint16_t size, uint16_t flags) {
    const uint16_t segment = _cpu.segment(Cpu16::DS);
    LocalHeap *heap = localHeap(segment);
    if (!heap)
        return 0;
    const auto it = localFind(segment, *heap, handle);
    if (it == heap->blocks.end())
        return 0;
    if (flags & kModify) {
        it->second.flags = flags & ~kModify;
        return handle;
    }
    const LocalBlock old = it->second;
    const uint16_t from = it->first;
    // In place, if what follows is free.
    const auto next = std::next(it);
    const uint32_t end = next != heap->blocks.end() ? next->first : heap->end;
    const uint32_t needs = std::max<uint32_t>((size + kLocalUnit - 1u) / kLocalUnit * kLocalUnit, kLocalUnit);
    if (from + needs <= end) {
        if (needs > old.size)
            std::fill_n(_cpu.at(farPointer(segment, uint16_t(from + old.size)), needs - old.size), needs - old.size,
                        uint8_t(0));
        it->second.size = uint16_t(needs);
        return handle;
    }
    if (!old.handle && !(flags & kMovable)) // it may not move
        return 0;
    const uint16_t to = localPlace(segment, *heap, size);
    if (!to)
        return 0;
    std::copy_n(_cpu.at(farPointer(segment, from), old.size), old.size, _cpu.at(farPointer(segment, to), old.size));
    LocalBlock &block = heap->blocks[to];
    block.flags = old.flags;
    block.handle = old.handle;
    block.locks = old.locks;
    heap->blocks.erase(from);
    if (!block.handle)
        return to;
    _cpu.write16(farPointer(segment, block.handle), to);
    return block.handle;
}

void Win16Process::provideLocalMemory() {
    const auto find = [this](const Arguments &a) -> LocalBlock * {
        LocalHeap *heap = localHeap();
        if (!heap)
            return nullptr;
        const auto it = localFind(_cpu.segment(Cpu16::DS), *heap, a.word(0));
        return it != heap->blocks.end() ? &it->second : nullptr;
    };
    provide("KERNEL", 4, "LocalInit", {2, 2, 2}, [this](const Arguments &a) {
        const uint16_t segment = a.word(0) ? a.word(0) : _cpu.segment(Cpu16::DS);
        const uint32_t size = std::min(_memory.size(segment), kSegmentEnd);
        if (!size || a.word(2) > size)
            return 0u;
        if (a.word(1))
            localInit(segment, a.word(1), a.word(2));
        else // so many bytes at the segment's end
            localInit(segment, uint16_t(size - a.word(2)), uint16_t(size));
        return 1u;
    });
    provide("KERNEL", 5, "LocalAlloc", {2, 2},
            [this](const Arguments &a) { return localAlloc(_cpu.segment(Cpu16::DS), a.word(1), a.word(0)); });
    provide("KERNEL", 6, "LocalReAlloc", {2, 2, 2},
            [this](const Arguments &a) { return localRealloc(a.word(0), a.word(1), a.word(2)); });
    provide("KERNEL", 7, "LocalFree", {2}, [this](const Arguments &a) {
        LocalHeap *heap = localHeap();
        if (!heap)
            return uint32_t(a.word(0));
        const auto it = localFind(_cpu.segment(Cpu16::DS), *heap, a.word(0));
        if (it == heap->blocks.end())
            return uint32_t(a.word(0));
        localRelease(*heap, it);
        return 0u;
    });
    provide("KERNEL", 8, "LocalLock", {2}, [this, find](const Arguments &a) {
        if (LocalBlock *block = find(a); block && block->handle && block->locks < 0xff)
            ++block->locks;
        return localAddress(_cpu.segment(Cpu16::DS), a.word(0));
    });
    provide("KERNEL", 9, "LocalUnlock", {2}, [find](const Arguments &a) {
        LocalBlock *block = find(a);
        if (block && block->locks)
            --block->locks;
        return block && block->locks ? 1u : 0u;
    });
    provide("KERNEL", 10, "LocalSize", {2}, [find](const Arguments &a) {
        const LocalBlock *block = find(a);
        return block ? block->size : 0u;
    });
    provide("KERNEL", 13, "LocalCompact", {2}, [this](const Arguments &) {
        const LocalHeap *heap = localHeap();
        if (!heap)
            return 0u;
        uint32_t at = heap->start;
        uint32_t largest = 0;
        for (const auto &[start, block] : heap->blocks) {
            largest = std::max(largest, start - at);
            at = uint32_t(start) + block.size;
        }
        return std::max(largest, heap->end - at);
    });
}

} // namespace reluva::x86
