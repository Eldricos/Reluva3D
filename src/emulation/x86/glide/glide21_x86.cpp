// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/glide/glide21_x86.h"

#include <algorithm>

namespace reluva::glide {

using x86::Cpu;

Glide21Dll::Glide21Dll(Cpu &cpu, x86::Arena &memory, Board board) : Glide2Dll(cpu, memory, "glide.dll", board) {
    glide().version = "Glide Version 2.1";
    addOld();
}

// grSstOpen(resolution, refresh, colour format, origin, smoothing, buffers).
// It has no count of auxiliary buffers, so there's one wherever the memory
// allows. Smoothing asks for the video output's filter (Board::videoFilter).
bool Glide21Dll::open(const Cpu &c) {
    for (const int aux : {1, 0})
        if (glide().sstWinOpen(0, int(c.arg(0)), int(c.arg(1)), int(c.arg(2)), int(c.arg(3)), int(c.arg(5)), aux)) {
            glide().pipeline().setVideoSmoothing(c.arg(4) == kSmoothingEnable);
            _readBuffer = _writeBuffer = kBufferBack;
            _writeMode = kLfb565;
            _origin = 0;
            _bypass = false;
            fillCopies(); // of a window open before, for this one's size
            return true;
        }
    return false;
}

bool Glide21Dll::writeLock(int buffer, Glide2LfbLock &lock) {
    // The mode is set apart from the buffer; where they don't suit each
    // other, the buffer's own format.
    for (const int mode : {_writeMode, int(kLfbAny)})
        if (glide().lfbLock(1, buffer, mode, _origin, !_bypass, lock)) {
            glide().lfbUnlock(1, buffer);
            return true;
        }
    return false;
}

bool Glide21Dll::readLock(int buffer, Glide2LfbLock &lock) {
    if (!glide().lfbLock(0, buffer, kLfbAny, _origin, false, lock))
        return false;
    glide().lfbUnlock(0, buffer);
    return true;
}

uint32_t Glide21Dll::pointer(std::map<int, Mirror> &copies, int buffer, const Glide2LfbLock &lock) {
    Mirror &m = copies[buffer];
    if (!makeMirror(m, lock)) {
        copies.erase(buffer);
        return 0;
    }
    fillMirror(m);
    return m.address;
}

void Glide21Dll::fillCopies() {
    Glide2LfbLock lock;
    for (auto &[buffer, m] : _reads)
        if (readLock(buffer, lock) && makeMirror(m, lock))
            fillMirror(m);
    for (auto &[buffer, m] : _writes)
        if (writeLock(buffer, lock) && makeMirror(m, lock))
            fillMirror(m);
}

void Glide21Dll::writeBack() {
    for (auto &[buffer, m] : _writes) {
        if (!glide().pipeline().buffer(buffer))
            continue;
        flushMirror(m);
        fillMirror(m); // nothing left to write back a second time
    }
}

// guFbReadRegion(x, y, width, height, to, stride) and guFbWriteRegion(x, y,
// width, height, from, stride): one pixel after another as the pointers'
// words would be, in the buffer whose pointer was asked for last.
void Glide21Dll::readRegion(const Cpu &c) {
    glide().pipeline().sync();
    for (int row = 0; row < int(c.arg(3)) && row < glide().pipeline().height(); ++row) {
        const uint32_t to = c.arg(4) + uint32_t(row) * c.arg(5);
        const int width = std::clamp(int(c.arg(2)), 0, glide().pipeline().width());
        if (!guest(to, uint32_t(width) * 2))
            return;
        for (int x = 0; x < width; ++x)
            _cpu.write16(to + uint32_t(x) * 2,
                         glide().lfbRead(_readBuffer, int(c.arg(0)) + x, int(c.arg(1)) + row, _origin == 1));
    }
}

void Glide21Dll::writeRegion(const Cpu &c) {
    Glide2LfbLock lock;
    if (!writeLock(_writeBuffer, lock))
        return;
    const auto bytes = uint32_t(lock.bytesPerPixel);
    const int width = std::clamp(int(c.arg(2)), 0, glide().pipeline().width());
    for (int row = 0; row < int(c.arg(3)) && row < glide().pipeline().height(); ++row) {
        const uint32_t from = c.arg(4) + uint32_t(row) * c.arg(5);
        if (!guest(from, uint32_t(width) * bytes))
            return;
        for (int x = 0; x < width; ++x) {
            const uint32_t at = from + uint32_t(x) * bytes;
            glide().lfbWrite(lock, int(c.arg(0)) + x, int(c.arg(1)) + row, bytes == 2 ? c.read16(at) : c.read32(at));
        }
    }
}

void Glide21Dll::addOld() {
    add("grSstOpen", 24, [this](Cpu &c) { return open(c) ? 1u : 0u; });
    // GR_PASSTHRU_SHOW_VGA, then GR_PASSTHRU_SHOW_SST1.
    add("grSstPassthruMode", 4, [this](Cpu &c) {
        glide().sstControl(c.arg(0) ? kControlActivate : kControlDeactivate);
        return 0u;
    });

    add("grLfbBegin", 0, [this](Cpu &) {
        fillCopies();
        return 0u;
    });
    add("grLfbEnd", 0, [this](Cpu &) {
        writeBack();
        return 0u;
    });
    add("grLfbGetReadPtr", 4, [this](Cpu &c) {
        Glide2LfbLock lock;
        const int buffer = int(c.arg(0));
        if (!readLock(buffer, lock))
            return 0u;
        writeBack(); // what was written before is there to be read
        _readBuffer = buffer;
        return pointer(_reads, buffer, lock);
    });
    add("grLfbGetWritePtr", 4, [this](Cpu &c) {
        Glide2LfbLock lock;
        const int buffer = int(c.arg(0));
        if (!writeLock(buffer, lock))
            return 0u;
        writeBack();
        _writeBuffer = buffer;
        return pointer(_writes, buffer, lock);
    });
    // Each changes how later writes through a pointer already given are
    // taken, so those before are written back first.
    add("grLfbWriteMode", 4, [this](Cpu &c) {
        writeBack();
        _writeMode = int(c.arg(0));
        fillCopies();
        return 0u;
    });
    add("grLfbOrigin", 4, [this](Cpu &c) {
        writeBack();
        _origin = int(c.arg(0));
        fillCopies();
        return 0u;
    });
    add("grLfbBypassMode", 4, [this](Cpu &c) {
        writeBack();
        _bypass = c.arg(0) != 0;
        fillCopies();
        return 0u;
    });
    add("guFbReadRegion", 24, [this](Cpu &c) {
        readRegion(c);
        return 0u;
    });
    add("guFbWriteRegion", 24, [this](Cpu &c) {
        writeRegion(c);
        return 0u;
    });
}

} // namespace reluva::glide
