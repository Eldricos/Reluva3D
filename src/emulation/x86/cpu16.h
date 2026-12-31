// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reluva::x86 {

class Coprocessor;

/** An address in 16-bit code: the selector in the high half, the offset in the low one. */
using FarPointer = uint32_t;
/** One from its halves. */
constexpr FarPointer farPointer(uint16_t selector, uint16_t offset) {
    return uint32_t(selector) << 16 | offset;
}

/**
 * A 386 running 16-bit protected-mode code, as Windows 3.1's programs are
 * (docs/common/x86/cpu16.md): interpreted, apart from Cpu, whose memory is
 * flat. Memory is reached through selectors, each a piece of it with a
 * base, a limit and rights; what they forbid faults.
 *
 * Native functions have addresses in a segment of their own: a far call
 * there runs a C++ function, which reads its arguments from the stack.
 */
class Cpu16 {
public:
    /** The general registers' and the segment registers' numbers, as instructions have them. */
    ///@{
    enum Reg { AX, CX, DX, BX, SP, BP, SI, DI };
    enum Seg { ES, CS, SS, DS, FS, GS };
    ///@}
    /** The flags' bits. */
    ///@{
    static constexpr uint32_t CF = 1u << 0;
    static constexpr uint32_t PF = 1u << 2;
    static constexpr uint32_t AF = 1u << 4;
    static constexpr uint32_t ZF = 1u << 6;
    static constexpr uint32_t SF = 1u << 7;
    static constexpr uint32_t TF = 1u << 8;
    static constexpr uint32_t IF = 1u << 9;
    static constexpr uint32_t DF = 1u << 10;
    static constexpr uint32_t OF = 1u << 11;
    static constexpr uint32_t NT = 1u << 14;
    static constexpr uint32_t AC = 1u << 18;
    ///@}

    /** With so many bytes of memory, zeroed. */
    explicit Cpu16(uint32_t memorySize);
    ~Cpu16();
    Cpu16(const Cpu16 &) = delete;
    Cpu16 &operator=(const Cpu16 &) = delete;

    // Memory.

    /** What a selector stands for. */
    struct Descriptor {
        uint32_t base = 0;     // in memory()
        uint32_t limit = 0;    // the last offset there is
        bool present = false;  // false: not a selector
        bool code = false;     // may be run, and not written
        bool writable = false; // data only
    };
    /** All of it, by linear address. */
    std::vector<uint8_t> &memory() { return _memory; }
    /**
     * So many selectors never used before or freed since, one after another
     * 8 apart, not standing for anything yet. One alone is the last freed, as
     * programs come to rely on: SimAnt looks at a block it has just freed
     * and allocated again (2:81b2).
     * @return The first; 0 if there aren't enough.
     */
    uint16_t allocateSelectors(uint32_t count = 1);
    /** Changes what a selector stands for, in the segment registers that hold it too. */
    void setDescriptor(uint16_t selector, const Descriptor &descriptor);
    /** What it stands for; not present if nothing. */
    const Descriptor &descriptor(uint16_t selector) const { return _descriptors[indexOf(selector)]; }
    /** Gives selectors back; a segment register that holds one is made null. */
    void freeSelectors(uint16_t first, uint32_t count = 1);
    /** The `size` bytes at an address, or null if they aren't all in its segment and memory. */
    ///@{
    uint8_t *at(FarPointer address, uint32_t size);
    const uint8_t *at(FarPointer address, uint32_t size) const;
    ///@}
    /** Reads and writes for native code: out of range reads 0, writes are dropped. */
    ///@{
    uint8_t read8(FarPointer a) const;
    uint16_t read16(FarPointer a) const;
    uint32_t read32(FarPointer a) const;
    void write8(FarPointer a, uint8_t v);
    void write16(FarPointer a, uint16_t v);
    void write32(FarPointer a, uint32_t v);
    ///@}
    /** The NUL-terminated string at an address, cut at `max` characters or the segment's end. */
    std::string string(FarPointer address, size_t max = 4096) const;

    // Registers.

    std::array<uint32_t, 8> reg{};
    uint32_t ip = 0;
    uint32_t flags = 0x202;
    /** The low half of a register, the high one kept as it's set. */
    ///@{
    uint16_t get16(int r) const { return uint16_t(reg[size_t(r)]); }
    void set16(int r, uint16_t v) { reg[size_t(r)] = (reg[size_t(r)] & 0xffff0000u) | v; }
    ///@}
    /** A segment register's selector. */
    uint16_t segment(int s) const { return _segments[size_t(s)].selector; }
    /** Loads one, as MOV does; false, changing nothing, where MOV would fault. */
    bool setSegment(int s, uint16_t selector);

    // Native code.

    /**
     * A C++ function called by far address. It sets AX (and DX) for its
     * result, and returns how many bytes of arguments to take off the
     * stack: all of them for Pascal's calls, 0 for C's.
     */
    using Native = std::function<uint16_t(Cpu16 &cpu)>;
    /**
     * An address for a native function.
     * @param name For faults and nativeName().
     * @return 0 if there are no more (65535).
     */
    FarPointer addNative(std::string name, Native function);
    /** The name of the native function at an address, or null. */
    const std::string *nativeName(FarPointer address) const;
    /**
     * From a native function: the word `offset` bytes into its arguments. A
     * Pascal call's last argument is first.
     */
    ///@{
    uint16_t arg16(uint16_t offset) const;
    uint32_t arg32(uint16_t offset) const { return arg16(offset) | uint32_t(arg16(uint16_t(offset + 2))) << 16; }
    ///@}
    // INT's: false for one nobody answers, which faults. The registers are
    // the program's, IP past the instruction.
    std::function<bool(Cpu16 &cpu, uint8_t number)> interrupt;
    // IN and OUT, of 1, 2 or 4 bytes; without them, they fault.
    std::function<uint32_t(Cpu16 &cpu, uint16_t port, int size)> portIn;
    std::function<void(Cpu16 &cpu, uint16_t port, uint32_t value, int size)> portOut;

    // Running.

    /**
     * Calls a far function with these words pushed, in order (as Pascal
     * does), and gives DX:AX. Every register but the flags is then as
     * before. Fails on a fault, naming where. Natives may call back in.
     */
    Error call(FarPointer address, const std::vector<uint16_t> &arguments, uint32_t &result);
    /** How many call()s are under way, one inside another. */
    int callDepth() const { return _callDepth; }
    /** Runs from where the registers say until the program ends the run (abort()) or faults. */
    Error run();
    /** From native code or an interrupt's: ends the run, or the outermost call, with an error once it returns. */
    void abort(std::string message);
    /** Asks a run on another thread to end with an error. Safe from any thread. */
    void requestStop() { _stop.store(true, std::memory_order_relaxed); }
    /** Whether either has been asked for and the run hasn't ended yet, for native code that waits. */
    bool isStopping() const { return !_abort.empty() || _stop.load(std::memory_order_relaxed); }
    /** Ends a run with an error after so many more instructions (0: never). */
    void setInstructionLimit(uint64_t limit) { _limitAt = limit ? _executed + limit : ~uint64_t(0); }
    /** The instructions run so far. */
    uint64_t executed() const { return _executed; }
    /** Runs one instruction, or a native function if that's where it is. */
    Error step();

private:
    struct Fault {
        std::string message;
    };
    struct Segment {
        uint16_t selector = 0;
        Descriptor d;
    };
    struct NativeEntry {
        std::string name;
        Native function;
    };
    // An instruction's register or memory operand.
    struct Operand {
        bool memory = false;
        int reg = 0; // the register, if it's not memory
        int segment = DS;
        uint32_t offset = 0;
    };

    static size_t indexOf(uint16_t selector) { return selector >> 3 | (selector & 4 ? 0x2000u : 0u); }
    [[noreturn]] static void fault(const std::string &message);
    std::string where() const;
    void loadSegment(int s, uint16_t selector);

    uint32_t load(int segment, uint32_t offset, int size);
    void store(int segment, uint32_t offset, uint32_t value, int size);
    uint8_t *access(int segment, uint32_t offset, uint32_t size, bool write);
    uint32_t fetch(int size);
    uint32_t fetchSigned8(int size);
    uint32_t getReg(int r, int size) const;
    void setReg(int r, uint32_t v, int size);
    void push(uint32_t v, int size);
    uint32_t pop(int size);
    void pushSegment(int s);
    void popSegment(int s);

    void decodeModrm();
    uint32_t loadRm(int size) { return _rm.memory ? load(_rm.segment, _rm.offset, size) : getReg(_rm.reg, size); }
    void storeRm(uint32_t v, int size);
    uint32_t secondOffset() const;
    void needMemory() const;
    int stringSegment() const { return _override >= 0 ? _override : DS; }

    bool flag(uint32_t f) const { return flags & f; }
    void setFlag(uint32_t f, bool on) { flags = on ? flags | f : flags & ~f; }
    void setResultFlags(uint32_t r, int size);
    void setFlagsRegister(uint32_t v, int size);
    uint32_t alu(int op, uint32_t a, uint32_t b, int size);
    uint32_t incDec(uint32_t v, int change, int size);
    uint32_t shift(int op, uint32_t v, uint32_t count, int size);
    uint32_t doubleShift(bool left, uint32_t v, uint32_t in, uint32_t count, int size);
    uint32_t signedMultiply(uint32_t a, uint32_t b, int size);
    bool condition(int cc) const;
    void group3(int size);
    void group5();
    void decimal(uint8_t op);
    void bitTest(int op, uint32_t bit, int size, bool fromRegister);
    void enter();
    void stringOp(uint8_t op);
    uint32_t readPort(uint16_t port, int size);
    void writePort(uint16_t port, uint32_t value, int size);
    void stringStep(uint8_t op, int size);
    void loadFar(int segment);
    void twoByte();
    void x87(uint8_t op);
    void jump(uint32_t to);
    void farJump(uint16_t selector, uint32_t offset);
    void farCall(uint16_t selector, uint32_t offset);
    void farReturn(uint32_t extra);
    void interruptBy(uint8_t number);
    void execute();
    void one();
    void callNative();
    void endIfAborted();
    Error failure(const Fault &f);

    std::vector<uint8_t> _memory;
    std::vector<Descriptor> _descriptors; // the GDT's, then the LDT's
    std::vector<uint16_t> _freed;         // selectors free now but used before, the last freed at the end
    std::array<Segment, 6> _segments{};
    std::vector<NativeEntry> _natives; // by offset; the first is where calls return to
    uint16_t _nativeSelector = 0;
    std::unique_ptr<Coprocessor> _x87;

    // The instruction being run.
    uint32_t _start = 0;
    uint16_t _startSegment = 0;
    int _operandSize = 2;
    int _addressSize = 2;
    int _override = -1; // a segment prefix's
    int _repeat = 0;    // 0xf2, 0xf3
    int _regField = 0;
    uint8_t _modrm = 0;
    Operand _rm;

    std::string _abort;
    int _callDepth = 0;
    std::atomic<bool> _stop{false};
    uint64_t _executed = 0;
    uint64_t _limitAt = ~uint64_t(0);
};

} // namespace reluva::x86
