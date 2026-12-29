// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Both processors' state, saved and loaded (docs/common/state.md).

#include "emulation/x86/coprocessor.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/cpu16.h"

namespace reluva::x86 {

void Cpu::sync(SavedState &s, Fpu &fpu) {
    s.io(fpu.regs);
    s.io(fpu.top);
    s.io(fpu.tags);
    s.io(fpu.control);
    s.io(fpu.status);
    s.io(fpu.exact);
    s.io(fpu.exactValid);
    s.io(fpu.mm);
    s.io(fpu.mmDouble);
    s.io(fpu.mmValid);
    if (s.isLoading())
        fpu.top &= 7;
}

void Cpu::forgetCode() {
    noteWrite(0, memorySize());
    renewCodeEpoch();
}

void Cpu::sync(SavedState &s) {
    s.part("cpu");
    s.io(reg);
    s.io(eip);
    s.io(eflags);
    s.io(fsBase);
    s.io(sreg);
    sync(s, fpu);
    s.io(_segmentBase);
    s.io(_segmented);
    s.io(_code16);
    s.io(_executed);
    bool dos = _dos != nullptr;
    s.io(dos);
    if (dos != (_dos != nullptr)) {
        s.fail("a processor that isn't running a DOS program");
        return;
    }
    if (_dos) {
        for (Gate &g : _dos->gates) {
            s.io(g.selector);
            s.io(g.offset);
            s.io(g.present);
            s.io(g.trap);
        }
        s.io(_dos->line);
        s.io(_dos->halted);
        s.io(_dos->external);
        s.io(_dos->heldAt);
    }
    s.memory(_memory.data(), _memory.size());
    if (s.isLoading()) {
        forgetCode();
        // A raised line is seen to between instructions, as setInterruptLine() asks.
        if (_dos && _dos->line)
            _stop.fetch_or(kAttention, std::memory_order_relaxed);
    }
}

void Cpu16::sync(SavedState &s) {
    s.part("cpu16");
    s.io(reg);
    s.io(ip);
    s.io(flags);
    uint64_t count = _descriptors.size();
    s.io(count);
    if (count != _descriptors.size()) {
        s.fail("a processor with another number of selectors");
        return;
    }
    for (Descriptor &d : _descriptors) {
        s.io(d.base);
        s.io(d.limit);
        s.io(d.present);
        s.io(d.code);
        s.io(d.writable);
    }
    s.io(_freed);
    for (Segment &seg : _segments) {
        s.io(seg.selector);
        s.io(seg.d.base);
        s.io(seg.d.limit);
        s.io(seg.d.present);
        s.io(seg.d.code);
        s.io(seg.d.writable);
    }
    s.io(_real);
    s.io(_protectedExceptions);
    s.io(_a20Mask);
    s.io(_line);
    s.io(_external);
    s.io(_halted);
    s.io(_heldAt);
    s.io(_executed);
    _x87->sync(s);
    s.memory(_memory.data(), _memory.size());
}

} // namespace reluva::x86
