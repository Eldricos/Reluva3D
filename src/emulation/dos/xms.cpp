// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/xms.h"

#include <algorithm>
#include <cstring>

namespace reluva::dos {

namespace {

using x86::Cpu;

// XMS 3.0's errors, in BL *(published)*.
constexpr uint8_t kNotImplemented = 0x80;
constexpr uint8_t kA20Error = 0x82;
constexpr uint8_t kHmaInUse = 0x91;
constexpr uint8_t kHmaNotAllocated = 0x93;
constexpr uint8_t kA20StillOn = 0x94;
constexpr uint8_t kNoMemory = 0xa0;
constexpr uint8_t kNoHandles = 0xa1;
constexpr uint8_t kBadHandle = 0xa2;
constexpr uint8_t kBadSourceHandle = 0xa3;
constexpr uint8_t kBadSourceOffset = 0xa4;
constexpr uint8_t kBadDestinationHandle = 0xa5;
constexpr uint8_t kBadDestinationOffset = 0xa6;
constexpr uint8_t kBadLength = 0xa7;
constexpr uint8_t kNotLocked = 0xaa;
constexpr uint8_t kLocked = 0xab;
constexpr uint8_t kLockOverflow = 0xac;
constexpr uint8_t kNoUmb = 0xb1;
constexpr uint8_t kBadUmb = 0xb2;

void setLow(Caller &cpu, int r, uint16_t v) {
    cpu.reg(r) = (cpu.reg(r) & 0xffff0000u) | v;
}

uint16_t low(Caller &cpu, int r) {
    return uint16_t(cpu.reg(r));
}

void setBl(Caller &cpu, uint8_t v) {
    cpu.reg(Cpu::EBX) = (cpu.reg(Cpu::EBX) & 0xffffff00u) | v;
}

// AX 1, or AX 0 and BL the error.
void result(Caller &cpu, uint8_t error) {
    setLow(cpu, Cpu::EAX, error ? 0 : 1);
    if (error)
        setBl(cpu, error);
}

uint16_t clip16(uint32_t v) {
    return uint16_t(std::min<uint32_t>(v, 0xffff));
}

} // namespace

Xms::Xms(const Settings &settings) : _settings(settings), _blocks(size_t(settings.handles)) {
}

bool Xms::multiplex(Caller &cpu, uint32_t entry) {
    const uint16_t ax = low(cpu, Cpu::EAX);
    if (ax == 0x4300) {
        cpu.reg(Cpu::EAX) = (cpu.reg(Cpu::EAX) & 0xffffff00u) | 0x80;
        return true;
    }
    if (ax == 0x4310) {
        cpu.setSegment(Cpu::kEs, uint16_t(entry >> 16), (entry >> 16) << 4);
        setLow(cpu, Cpu::EBX, uint16_t(entry));
        return true;
    }
    return false;
}

Xms::Block *Xms::block(uint16_t handle) {
    if (handle == 0 || handle > _blocks.size() || !_blocks[handle - 1u].used)
        return nullptr;
    return &_blocks[handle - 1u];
}

uint32_t Xms::blockAddress(uint16_t handle) const {
    if (handle == 0 || handle > _blocks.size() || !_blocks[handle - 1u].used)
        return 0;
    return _settings.start + _blocks[handle - 1u].at * 1024;
}

bool Xms::freeBlock(uint16_t handle) {
    Block *b = block(handle);
    if (!b || b->locks)
        return false;
    *b = Block{};
    return true;
}

int Xms::freeHandles() const {
    return int(std::count_if(_blocks.begin(), _blocks.end(), [](const Block &b) { return !b.used; }));
}

int64_t Xms::room(uint32_t kib, int except) const {
    std::vector<const Block *> used;
    for (size_t i = 0; i < _blocks.size(); ++i)
        if (_blocks[i].used && int(i) != except)
            used.push_back(&_blocks[i]);
    std::stable_sort(used.begin(), used.end(), [](const Block *a, const Block *b) { return a->at < b->at; });
    uint32_t at = 0;
    for (const Block *b : used) {
        if (b->at - at >= kib)
            return at;
        at = std::max(at, b->at + b->kib);
    }
    return _settings.bytes / 1024 - at >= kib ? int64_t(at) : -1;
}

uint32_t Xms::freeKiB() const {
    uint32_t used = 0;
    for (const Block &b : _blocks)
        if (b.used)
            used += b.kib;
    return _settings.bytes / 1024 - used;
}

uint32_t Xms::largestKiB() const {
    uint32_t largest = 0;
    std::vector<const Block *> used;
    for (const Block &b : _blocks)
        if (b.used)
            used.push_back(&b);
    std::stable_sort(used.begin(), used.end(), [](const Block *a, const Block *b) { return a->at < b->at; });
    uint32_t at = 0;
    for (const Block *b : used) {
        largest = std::max(largest, b->at - at);
        at = std::max(at, b->at + b->kib);
    }
    return std::max(largest, _settings.bytes / 1024 - at);
}

uint16_t Xms::allocate(uint32_t kib, uint8_t &error) {
    const auto handle = std::find_if(_blocks.begin(), _blocks.end(), [](const Block &b) { return !b.used; });
    if (handle == _blocks.end()) {
        error = kNoHandles;
        return 0;
    }
    const int64_t at = room(kib);
    if (at < 0) {
        error = kNoMemory;
        return 0;
    }
    *handle = Block{uint32_t(at), kib, 0, true};
    error = 0;
    return uint16_t(handle - _blocks.begin() + 1);
}

// In place when there's room after it, or moved with its contents.
uint8_t Xms::reallocate(Caller &cpu, uint16_t handle, uint32_t kib) {
    Block *b = block(handle);
    if (!b)
        return kBadHandle;
    if (b->locks)
        return kLocked;
    const int self = handle - 1;
    uint32_t end = _settings.bytes / 1024;
    for (size_t i = 0; i < _blocks.size(); ++i)
        if (_blocks[i].used && int(i) != self && _blocks[i].at >= b->at)
            end = std::min(end, _blocks[i].at);
    if (b->at + kib <= end) {
        b->kib = kib;
        return 0;
    }
    const int64_t at = room(kib, self);
    if (at < 0)
        return kNoMemory;
    uint8_t *base = cpu.memory().data() + _settings.start;
    std::memmove(base + uint64_t(at) * 1024, base + uint64_t(b->at) * 1024, size_t(b->kib) * 1024);
    b->at = uint32_t(at);
    b->kib = kib;
    return 0;
}

// 0Bh's structure at DS:SI: the length, then the source's handle and
// offset, then the destination's; a handle of 0 an offset that's a
// segment and offset in its high and low words.
uint8_t Xms::move(Caller &cpu) {
    const std::span<uint8_t> memory = cpu.memory();
    const uint32_t at = cpu.base(Cpu::kDs) + low(cpu, Cpu::ESI);
    if (uint64_t(at) + 16 > memory.size())
        return kBadLength;
    const auto get32 = [&](uint32_t o) {
        uint32_t v = 0;
        std::memcpy(&v, memory.data() + at + o, 4);
        return v;
    };
    const auto get16 = [&](uint32_t o) { return uint16_t(memory[at + o] | memory[at + o + 1] << 8); };
    const uint32_t length = get32(0);
    if (length & 1)
        return kBadLength;
    // Where a handle and offset are, in the processor's memory.
    const auto place = [&](uint16_t handle, uint32_t offset, uint8_t badHandle, uint8_t badOffset, uint64_t &linear) {
        if (handle == 0) {
            linear = (offset >> 16) * 16u + (offset & 0xffff);
            return linear + length <= 0x110000 ? uint8_t(0) : kBadLength;
        }
        const Block *b = block(handle);
        if (!b)
            return badHandle;
        if (offset > uint64_t(b->kib) * 1024)
            return badOffset;
        if (uint64_t(offset) + length > uint64_t(b->kib) * 1024)
            return kBadLength;
        linear = _settings.start + uint64_t(b->at) * 1024 + offset;
        return uint8_t(0);
    };
    uint64_t from = 0;
    uint64_t to = 0;
    if (const uint8_t e = place(get16(4), get32(6), kBadSourceHandle, kBadSourceOffset, from))
        return e;
    if (const uint8_t e = place(get16(10), get32(12), kBadDestinationHandle, kBadDestinationOffset, to))
        return e;
    if (to + length > memory.size() || from + length > memory.size())
        return kBadLength;
    std::memmove(memory.data() + to, memory.data() + from, length);
    cpu.noteWrite(uint32_t(to), length);
    return 0;
}

void Xms::updateA20() const {
    if (setA20)
        setA20(_global || _local > 0);
}

// XMS 3.0's functions *(published)*.
void Xms::call(Caller &cpu) {
    const auto ah = uint8_t(cpu.reg(Cpu::EAX) >> 8);
    const uint16_t dx = low(cpu, Cpu::EDX);
    switch (ah) {
    case 0x00: // the version 3.00, the driver's 3.95, and the high memory area there
        setLow(cpu, Cpu::EAX, 0x0300);
        setLow(cpu, Cpu::EBX, 0x0395);
        setLow(cpu, Cpu::EDX, 1);
        return;
    case 0x01: // the high memory area, for a program (FFFFh) or a TSR's DX bytes: there's no minimum
        result(cpu, _hmaUsed ? kHmaInUse : 0);
        _hmaUsed = true;
        return;
    case 0x02:
        result(cpu, _hmaUsed ? 0 : kHmaNotAllocated);
        _hmaUsed = false;
        return;
    case 0x03:
        _global = true;
        updateA20();
        result(cpu, 0);
        return;
    case 0x04:
        _global = false;
        updateA20();
        result(cpu, _local > 0 ? kA20StillOn : 0);
        return;
    case 0x05:
        ++_local;
        updateA20();
        result(cpu, 0);
        return;
    case 0x06:
        if (_local == 0) {
            result(cpu, kA20Error);
            return;
        }
        --_local;
        updateA20();
        result(cpu, _global || _local > 0 ? kA20StillOn : 0);
        return;
    case 0x07:
        setLow(cpu, Cpu::EAX, a20 && a20() ? 1 : 0);
        setBl(cpu, 0);
        return;
    case 0x08: // KiB in the largest free block, and in all: 64 MB at most
        setLow(cpu, Cpu::EAX, clip16(largestKiB()));
        setLow(cpu, Cpu::EDX, clip16(freeKiB()));
        setBl(cpu, freeKiB() ? 0 : kNoMemory);
        return;
    case 0x88:
        cpu.reg(Cpu::EAX) = largestKiB();
        cpu.reg(Cpu::EDX) = freeKiB();
        cpu.reg(Cpu::ECX) = _settings.start + _settings.bytes - 1; // the highest address
        setBl(cpu, freeKiB() ? 0 : kNoMemory);
        return;
    case 0x09:
    case 0x89: {
        uint8_t error = 0;
        const uint16_t handle = allocate(ah == 0x89 ? cpu.reg(Cpu::EDX) : dx, error);
        result(cpu, error);
        if (!error)
            setLow(cpu, Cpu::EDX, handle);
        return;
    }
    case 0x0a: {
        Block *b = block(dx);
        const uint8_t error = !b ? kBadHandle : b->locks ? kLocked : 0;
        if (!error)
            *b = Block{};
        result(cpu, error);
        return;
    }
    case 0x0b:
        result(cpu, move(cpu));
        return;
    case 0x0c: { // locked: its address in DX:BX
        Block *b = block(dx);
        if (!b || b->locks == 255) {
            result(cpu, b ? kLockOverflow : kBadHandle);
            return;
        }
        ++b->locks;
        const uint32_t address = _settings.start + b->at * 1024;
        result(cpu, 0);
        setLow(cpu, Cpu::EDX, uint16_t(address >> 16));
        setLow(cpu, Cpu::EBX, uint16_t(address));
        return;
    }
    case 0x0d: {
        Block *b = block(dx);
        const uint8_t error = !b ? kBadHandle : !b->locks ? kNotLocked : 0;
        if (!error)
            --b->locks;
        result(cpu, error);
        return;
    }
    case 0x0e:
    case 0x8e: { // BH the locks, BL (8Eh: CX) the free handles, DX (EDX) its KiB
        Block *b = block(dx);
        result(cpu, b ? 0 : kBadHandle);
        if (!b)
            return;
        if (ah == 0x0e) {
            setLow(cpu, Cpu::EBX, uint16_t(b->locks << 8 | std::min(freeHandles(), 255)));
            setLow(cpu, Cpu::EDX, clip16(b->kib));
        } else {
            setLow(cpu, Cpu::EBX, uint16_t(b->locks << 8 | (cpu.reg(Cpu::EBX) & 0xff)));
            setLow(cpu, Cpu::ECX, uint16_t(freeHandles()));
            cpu.reg(Cpu::EDX) = b->kib;
        }
        return;
    }
    case 0x0f:
    case 0x8f:
        result(cpu, reallocate(cpu, dx, ah == 0x8f ? cpu.reg(Cpu::EBX) : low(cpu, Cpu::EBX)));
        return;
    case 0x10: // upper memory: none, and no smaller block to offer
        result(cpu, kNoUmb);
        setLow(cpu, Cpu::EDX, 0);
        return;
    case 0x11:
    case 0x12:
        result(cpu, kBadUmb);
        return;
    default:
        if (onUnsupported)
            onUnsupported(ah);
        result(cpu, kNotImplemented);
        return;
    }
}

void Xms::sync(SavedState &s) {
    s.part("xms");
    uint64_t blocks = _blocks.size();
    s.io(blocks);
    if (blocks != _blocks.size()) {
        s.fail("XMS of another number of handles");
        return;
    }
    for (Block &b : _blocks) {
        s.io(b.at);
        s.io(b.kib);
        s.io(b.locks);
        s.io(b.used);
        if (b.used && uint64_t(b.at) + b.kib > _settings.bytes / 1024)
            s.fail("an XMS block past its memory");
    }
    s.io(_hmaUsed);
    s.io(_global);
    s.io(_local);
}

} // namespace reluva::dos
