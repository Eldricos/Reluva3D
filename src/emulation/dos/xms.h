// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/dos/caller.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace reluva::dos {

/**
 * An XMS 3.0 driver, as HIMEM.SYS (docs/common/dos/xms.md): the high
 * memory area, address line 20, and blocks of extended memory by handle,
 * moved to and from conventional memory, locked for their address. Its
 * functions are called far with AH the function, as through the entry
 * 2Fh's 4310h gives.
 */
class Xms {
public:
    /** The blocks' memory: `bytes` of the processor's memory from `start` (past the high memory area). */
    struct Settings {
        uint32_t start = 0x110000;
        uint32_t bytes = 0;
        /** Handles a program may hold at once *(guessed)*: HIMEM's own default is 32. */
        int handles = 64;
    };

    explicit Xms(const Settings &settings);

    /** A call to the driver's entry: AH the function, the results as the specification gives them. */
    void call(Caller &cpu);
    /** 2Fh's 4300h (installed, AL 80h) and 4310h (ES:BX the entry, `entry`); false for others. */
    static bool multiplex(Caller &cpu, uint32_t entry);

    /** Sets address line 20 as the driver's functions ask; and gives it. */
    std::function<void(bool on)> setA20;
    std::function<bool()> a20;
    /** Called with a function (AH) that isn't supported: AX 0, BL 80h. */
    std::function<void(uint8_t function)> onUnsupported;

    /** KiB free in all, and in the largest block. */
    uint32_t freeKiB() const;
    uint32_t largestKiB() const;
    /** All the blocks' memory, in KiB. */
    uint32_t totalKiB() const { return _settings.bytes / 1024; }

    /** A block of `kib` for another of the memory's users (the DPMI host), as 09h gives one: its handle, 0 if not. */
    uint16_t allocateBlock(uint32_t kib) {
        uint8_t error = 0;
        return allocate(kib, error);
    }
    /** A block's linear address; 0 for a handle that isn't one. */
    uint32_t blockAddress(uint16_t handle) const;
    /** Frees a block, as 0Ah does: false for a handle that isn't one, or locked. */
    bool freeBlock(uint16_t handle);

    /** Its state, saved or loaded: the blocks and A20's counts; the blocks' memory is the processor's. */
    void sync(SavedState &s);

private:
    struct Block {
        uint32_t at = 0; // KiB from the start
        uint32_t kib = 0;
        int locks = 0;
        bool used = false;
    };
    Block *block(uint16_t handle);
    int freeHandles() const;
    // A block of `kib` where there's room, or -1; not `except`'s own room.
    int64_t room(uint32_t kib, int except = -1) const;
    uint16_t allocate(uint32_t kib, uint8_t &error);
    uint8_t reallocate(Caller &cpu, uint16_t handle, uint32_t kib);
    uint8_t move(Caller &cpu);
    void updateA20() const;

    Settings _settings;
    std::vector<Block> _blocks; // by handle, from 1
    bool _hmaUsed = false;
    bool _global = false; // A20 enabled globally (03h)
    int _local = 0;       // and locally (05h), counted
};

} // namespace reluva::dos
