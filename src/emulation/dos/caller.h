// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"
#include "emulation/x86/cpu16.h"

#include <cstdint>
#include <span>

namespace reluva::dos {

/**
 * The program's registers, segments and memory as DOS's and the BIOS's
 * services read and change them, on either processor.
 */
class Caller {
public:
    virtual ~Caller() = default;
    /** EAX to EDI, in the instructions' order (x86::Cpu::Reg). */
    virtual uint32_t &reg(int r) = 0;
    virtual uint32_t &flags() = 0;
    virtual std::span<uint8_t> memory() = 0;
    /** ES, CS, SS and DS (x86::Cpu::SegmentRegister): the value, and its base. */
    ///@{
    virtual uint16_t segment(int s) const = 0;
    virtual uint32_t base(int s) const = 0;
    virtual void setSegment(int s, uint16_t value, uint32_t base) = 0;
    ///@}
    /** Tells the processor that memory it may have compiled was written. */
    virtual void noteWrite(uint32_t /*at*/, uint32_t /*size*/) {}
    /**
     * For a service that waits, as the BIOS's for a key: has the call
     * asked again once an interrupt has come, interrupts on; false if
     * this caller can't wait, and the service gives what it has.
     */
    virtual bool retry() { return false; }
    /** The 32-bit processor, for what only it has: its gates, EXEC and a run's end; null on the other. */
    virtual x86::Cpu *cpu32() { return nullptr; }
};

/** The 32-bit processor as the caller. */
class CpuCaller : public Caller {
public:
    /** `retries`: the call came by an INT instruction, which retry() goes back to. */
    explicit CpuCaller(x86::Cpu &cpu, bool retries = false) : _cpu(cpu), _retries(retries) {}
    uint32_t &reg(int r) override { return _cpu.reg[size_t(r)]; }
    uint32_t &flags() override { return _cpu.eflags; }
    std::span<uint8_t> memory() override { return _cpu.memory(); }
    uint16_t segment(int s) const override { return _cpu.sreg[size_t(s)]; }
    uint32_t base(int s) const override { return _cpu.segmentBase(s); }
    void setSegment(int s, uint16_t value, uint32_t base) override { _cpu.setSegment(s, value, base); }
    void noteWrite(uint32_t at, uint32_t size) override { _cpu.noteWrite(at, size); }
    bool retry() override;
    x86::Cpu *cpu32() override { return &_cpu; }

private:
    x86::Cpu &_cpu;
    bool _retries;
};

/** The 16-bit processor in real mode as the caller: a segment's base 16 times its value. */
class RealCaller : public Caller {
public:
    explicit RealCaller(x86::Cpu16 &cpu) : _cpu(cpu) {}
    uint32_t &reg(int r) override { return _cpu.reg[size_t(r)]; }
    uint32_t &flags() override { return _cpu.flags; }
    std::span<uint8_t> memory() override { return _cpu.memory(); }
    uint16_t segment(int s) const override { return _cpu.segment(s); }
    uint32_t base(int s) const override { return uint32_t(_cpu.segment(s)) << 4; }
    void setSegment(int s, uint16_t value, uint32_t) override { _cpu.setSegment(s, value); }

protected:
    x86::Cpu16 &cpu() { return _cpu; }

private:
    x86::Cpu16 &_cpu;
};

} // namespace reluva::dos
