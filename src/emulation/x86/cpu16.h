// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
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
 * base, a limit and rights; what they forbid faults. Or, once
 * setRealMode() is called, real-mode code, as DOS's programs are.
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
    ///@{
    std::vector<uint8_t> &memory() { return _memory; }
    const std::vector<uint8_t> &memory() const { return _memory; }
    ///@}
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

    // Real mode (docs/common/x86/cpu16.md#real-mode).

    /**
     * Runs real-mode code from now on, as a PC's processor starts: a
     * segment register's value is its base over 16, every segment 64 KB
     * that may be run and written, and interrupts go through the vector
     * table at 0. Native functions are at `nativeSegment`, which is
     * theirs alone; add them after this. The memory must reach 10FFF0h,
     * as FFFF:FFFF does. Can't be undone.
     */
    void setRealMode(uint16_t nativeSegment);
    bool realMode() const { return _real; }
    /**
     * Switches between real and protected mode, as a DOS extender's host
     * does by CR0, once setRealMode has given the natives their segment:
     * the segment registers keep what they held, and the host loads each
     * afresh in the new mode. Natives are then at nativeCode()'s
     * segment or selector, by the same offsets.
     */
    void switchMode(bool real) { _real = real; }
    /** Where natives are now: their segment in real mode, their selector in protected mode. */
    uint16_t nativeCode() const { return nativeCode(_real); }
    uint16_t nativeCode(bool real) const { return real ? _nativeSegment : _nativeSelector; }
    /**
     * In protected mode, offers a fault with an exception's number to
     * `interrupt` first (takingException() true, IP at the instruction):
     * true from it takes it, as a host's handler would; false ends the
     * run with the fault.
     */
    void setProtectedExceptions(bool on) { _protectedExceptions = on; }
    bool takingException() const { return _exception; }
    /** From native code: it has put CS:IP and the stack where they go, so no return is made for it. */
    void transfer() { _transferred = true; }
    /**
     * Address line 20, as the keyboard controller or port 92h gate it:
     * off, linear addresses come round at 1 MB as an 8086's do. On at the
     * start, as protected mode needs it.
     */
    ///@{
    void setA20(bool on) { _a20Mask = on ? ~0u : ~0x100000u; }
    bool a20() const { return _a20Mask == ~0u; }
    ///@}
    /**
     * Raises or lowers the external interrupt line, as a PIC does: while
     * it's raised and IF is set, run() takes the interrupt between two
     * instructions, `acknowledge` giving its vector, but not just after
     * an STI that set IF or a load of SS.
     */
    void setInterruptLine(bool raised) { _line = raised; }
    /** The vector of the external interrupt the line asks for, as an 8259A answers INTA. */
    std::function<uint8_t(Cpu16 &cpu)> acknowledge;
    /** Whether the interrupt being taken is the external one, for `interrupt`. */
    bool takingExternal() const { return _external; }
    /**
     * Gives the `bytes` from linear address `start` to a device, as the
     * VGA's window is its planes' when they're planar: instructions' loads
     * and stores there call it a byte at a time, not memory. A size of 0
     * gives them back to memory. Native code's reads and writes, and the
     * coprocessor's, still reach memory.
     */
    void setDeviceMemory(uint32_t start, uint32_t bytes, std::function<uint8_t(uint32_t offset)> load,
                         std::function<void(uint32_t offset, uint8_t value)> store);
    /** Whether HLT has stopped the processor until an interrupt is taken. */
    bool halted() const { return _halted; }
    /** Out of HLT, as an interrupt the host itself has served takes it: on to the next instruction. */
    void wake() { _halted = false; }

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
    /**
     * An address for a native function that's an interrupt's handler, for
     * the vector table, where its byte is IRET for a program that looks.
     * It returns as RETF 2 does from a BIOS's handler: its flags kept
     * for their results, but IF and TF the interrupted code's.
     * @return 0 if there are no more.
     */
    FarPointer addInterruptNative(std::string name, Native function);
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
    // INT's: false for one nobody answers, which faults, or in real mode
    // goes through the vector table. The registers are the program's, IP
    // past the instruction (at it, for an exception). In real mode it's
    // asked for every interrupt: INT, an exception or the external one.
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
    /** Runs from where the registers say until the program ends the run (abort()) or faults. */
    Error run();
    /** Why run(instructions) ended. */
    enum class RunEnd : uint8_t {
        kSlice,  // its instructions were run
        kHalted, // HLT, with no interrupt to take
        kYield,  // a native asked (yield())
    };
    /**
     * Runs so many instructions, a native function's call counting as
     * one, taking the external interrupt where it may; fewer if the
     * processor halts or a native yields. Fails on a fault.
     */
    Error run(uint64_t instructions, RunEnd &end);
    /** From native code: ends run(instructions) once the native returns. */
    void yield() { _yield = true; }
    /** Ends run(instructions) after the instruction being run, as a slice's end: for a device written. */
    void endRun() { _endRun = true; }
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

    /**
     * Its state, saved or loaded between runs: registers, segments, the
     * descriptors, the x87 unit and memory. Its natives and hooks are its
     * host's, made the same way before the load.
     */
    void sync(SavedState &s);

private:
    struct Fault {
        std::string message;
        int vector = -1; // in real mode, the exception's interrupt: 0, 5 or 6
    };
    struct Segment {
        uint16_t selector = 0;
        Descriptor d;
    };
    struct NativeEntry {
        std::string name;
        Native function;
        bool handler = false; // an interrupt's: returns as RETF 2 does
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
    // One that real mode takes as interrupt `vector`, and protected mode as a fault.
    [[noreturn]] static void exception(uint8_t vector, const std::string &message);
    // What loading `selector` gives: in real mode, its paragraph's 64 KB.
    Descriptor lookup(uint16_t selector) const;
    void enterInterrupt(uint8_t vector);
    // Before an instruction: the external interrupt, if it may be taken.
    void boundary();
    std::string where() const;
    void loadSegment(int s, uint16_t selector);

    uint32_t load(int segment, uint32_t offset, int size);
    void store(int segment, uint32_t offset, uint32_t value, int size);
    uint8_t *access(int segment, uint32_t offset, uint32_t size, bool write);
    uint32_t linearOf(int segment, uint32_t offset, uint32_t size, bool write) const;
    bool device(uint32_t linear) const { return linear - _deviceStart < _deviceBytes; }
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
    bool _real = false;
    bool _protectedExceptions = false;
    bool _exception = false;     // while one is offered to `interrupt`
    bool _transferred = false;   // by the native running now
    uint16_t _nativeSegment = 0; // in real mode
    uint32_t _a20Mask = ~0u;
    uint32_t _deviceStart = 0;
    uint32_t _deviceBytes = 0;
    std::function<uint8_t(uint32_t)> _deviceLoad;
    std::function<void(uint32_t, uint8_t)> _deviceStore;
    bool _line = false;
    bool _external = false;
    bool _halted = false;
    bool _yield = false;
    bool _endRun = false;
    // executed() just after an STI that set IF or a load of SS: an interrupt
    // waits for the instruction after it (Intel SDM vol. 3, 6.8.3).
    uint64_t _heldAt = ~uint64_t(0);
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
    std::atomic<bool> _stop{false};
    uint64_t _executed = 0;
    uint64_t _limitAt = ~uint64_t(0);
};

} // namespace reluva::x86
