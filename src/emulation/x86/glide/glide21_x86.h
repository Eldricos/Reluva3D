// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/glide/glide2_x86.h"

#include <cstdint>
#include <map>

namespace reluva::glide {

/**
 * The stand-in for glide.dll, Glide up to 2.1 (docs/common/graphics/glide.md,
 * Glide 2.1): Glide 2's exports, and the functions Glide 2.2 dropped when it
 * renamed the library glide2x.dll. Those are grSstOpen, the switch between
 * the two cards' pictures, and a linear frame buffer written through
 * pointers with a mode set apart from them.
 */
class Glide21Dll : public Glide2Dll {
public:
    /** As Glide2Dll's; the games it's for know only the Voodoo Graphics. */
    Glide21Dll(x86::Cpu &cpu, x86::Arena &memory, Board board = voodoo1Board());

private:
    void addOld();
    bool open(const x86::Cpu &c);
    // The lock that writes through `buffer`'s pointer as set up now; false
    // if the screen has no such buffer.
    bool writeLock(int buffer, Glide2LfbLock &lock);
    bool readLock(int buffer, Glide2LfbLock &lock);
    // The guest's copy behind a buffer's pointer, filled now; 0 for none.
    uint32_t pointer(std::map<int, Mirror> &copies, int buffer, const Glide2LfbLock &lock);
    void fillCopies();
    void writeBack();
    void readRegion(const x86::Cpu &c);
    void writeRegion(const x86::Cpu &c);

    // The copies whose addresses the program has, by buffer. It may keep an
    // address, as on the card it never changes, so each is filled again at
    // every grLfbBegin and written back at grLfbEnd.
    std::map<int, Mirror> _reads;
    std::map<int, Mirror> _writes;
    int _readBuffer = kBufferBack; // the last pointers' buffers, guFbReadRegion's and guFbWriteRegion's
    int _writeBuffer = kBufferBack;
    int _writeMode = kLfb565;
    int _origin = 0;      // GR_ORIGIN_UPPER_LEFT
    bool _bypass = false; // the pixel pipeline, for writes
};

} // namespace reluva::glide
