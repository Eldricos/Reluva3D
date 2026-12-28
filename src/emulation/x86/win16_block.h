// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the parts of Win16User share: its own.

#include "emulation/x86/win16_types.h"
#include "emulation/x86/win16_user.h"

#include <cstdint>

namespace reluva::x86 {

/** Emulated memory for a structure a window procedure is passed, for as long as this lasts. */
class Win16User::Block {
public:
    /** Zeroed; if there's no room, at() is a null pointer, which programs' writes fault on. */
    Block(Win16Process &process, uint32_t size) : _memory(process.memory()), _selector(_memory.allocate(size)) {}
    ~Block() {
        if (_selector)
            _memory.free(_selector);
    }
    Block(const Block &) = delete;
    Block &operator=(const Block &) = delete;

    /** Where it is, so many bytes in. */
    FarPointer at(uint16_t offset = 0) const { return farPointer(_selector, offset); }

private:
    SegmentMemory &_memory;
    uint16_t _selector;
};

} // namespace reluva::x86
