// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace reluva::x86 {

/**
 * Native code for the decoded-instruction cache's blocks (Cpu::runCached),
 * on x86-64 Windows and Linux. The commonest instructions (moves, LEA,
 * PUSH, POP, the arithmetic of Kind::kAlu, jumps, calls and returns, the
 * commonest x87 ones) become the host's own instructions; every other is a
 * direct call to its handler, as the interpreter's loop would make it.
 * Within a block the emulated registers are kept in the host's, and the
 * x87 ones in SSE's, from their first use on; whatever else reads them (a
 * handler, a fault, the end of the block) finds them where the Cpu keeps
 * them, as they're put back before it. Either way
 * an instruction does what its handler does, step for step: the registers
 * it writes and in what order, the memory check and the note of writes to
 * code pages; so the two agree to the instruction, and a fault leaves the
 * same state.
 *
 * The emulated eip and the instruction's start (for faults) are stored
 * only where something reads them: before each handler called, at a
 * fault, and before the dispatch. An access outside memory leaves its
 * instruction to be run again from its bytes (Layout::runFromBytes),
 * which faults as it should.
 *
 * A block's code begins by seeing that its bytes are unchanged since
 * checked (the code epoch) and that it's within the instruction limit (0
 * once asked to stop), counts itself, and ends in a jump to the next's, or
 * to the dispatch. That does what runCached's loop does between blocks
 * where all is ready: unless the run is over (eip at its return address),
 * it finds the next block's code and jumps to it. A native function at
 * eip is called from there too (Layout::callNative), and the dispatch
 * goes on after it. Anything else goes back to runCached, which sees to it.
 *
 * The code lives in one buffer of executable memory, which says how to
 * unwind through it (C++ exceptions, the faults, pass through it):
 * RtlAddFunctionTable on Windows, __register_frame on Linux. Every block's
 * code runs in the frame its entry made (rbx in the Cpu, by Layout::base, r12 the memory, r13
 * the code pages' marks, 32 bytes of argument space, and what the code
 * uses of the registers a function keeps); the dispatch leaves
 * it through that frame's epilogue.
 */
class Jit {
public:
    /** Whether this build and system can make native code. */
    static bool supported();
    /**
     * Whether instructions with flags can be made (Kind::kAlu): the host's
     * LAHF in 64-bit mode, which a few of the first x86-64 processors lack.
     */
    static bool flagsOps();

    /**
     * What's kept of a block's code, apart from it: its copy of the decoded
     * instructions, their count, where the block starts, and the code epoch
     * its bytes were last checked in, which the code compares as it starts.
     */
    struct Header {
        const void *entries;
        uint32_t count;
        uint32_t start;
        uint32_t epoch;
        uint32_t link; // the first of those that jump here, in the data; 0: none
    };
    /** Where the Cpu keeps what the code reads and writes. */
    struct Layout {
        // offsets into the Cpu: the first of those close together (the
        // registers, the x87 unit and what follows of the count), then each
        size_t closest;
        size_t reg;
        size_t eip;
        size_t start;
        size_t epoch;
        size_t fsBase;
        size_t eflags;
        // Cpu::fpu's
        size_t fpuRegs;
        size_t fpuTop;
        size_t fpuTags;
        size_t fpuControl;
        size_t fpuStatus;
        const uint8_t *memory; // its memory
        const uint8_t *pages;  // a byte per page, nonzero where code was cached
        uint32_t span;         // the memory's size less the first page (Cpu::valid)
        // Throws, for runCached to run the instruction at `start` from its
        // bytes: its memory isn't all there.
        void (*runFromBytes)(void *);
        // For going from block to block: offsets into the Cpu of the count
        // run, the block counted (its Header), and the run's return
        // address, where natives start and the count's limit (0 to stop);
        size_t executed;
        size_t counting;
        size_t runReturn;
        size_t runNative;
        size_t runEnd;
        // Where the natives are (from here up), and what runs one at eip
        // (Cpu::callNative's way), giving whether to go on (0: the run
        // stops for the thread to yield).
        uint32_t nativeBase;
        int (*callNative)(void *);
        // The address of the native that's _ftol, which the dispatch does
        // itself (0: none), and the count of those (64 bits).
        size_t truncation;
        size_t truncations;
        // How many slots the table of blocks has, less one: a power of two,
        // in pairs, by Cpu::slotOf (eip * 0x9e3779b1's top bits, the low
        // one cleared: a block is in either of the pair).
        uint32_t blockMask;
        /** How far into the Cpu the code's rbx points: what's near is within a byte's reach either way. */
        int32_t base() const { return int32_t(closest) + 128; }
    };
    /** Makes the buffer and the code every block shares; see ready(). */
    explicit Jit(const Layout &layout);
    ~Jit();
    Jit(const Jit &) = delete;
    Jit &operator=(const Jit &) = delete;
    /** Whether the buffer was made: if not, compile() makes nothing. */
    bool ready() const { return _base != nullptr; }

    /** What an instruction, as decoded (Cpu::Cached), becomes. */
    enum class Kind : uint8_t {
        kCall,      // its handler, called
        kMovRegRm,  // reg <- r/m (size 1, 2 or 4)
        kMovRmReg,  // r/m <- reg
        kMovRmImm,  // r/m <- imm
        kMovRegImm, // rm <- imm (4)
        kMovExtend, // reg (cc bytes) <- r/m (size 1 or 2), with its sign if alu
        kLea,       // reg <- the address
        kPushReg,   // push rm
        kPushImm,   // push imm
        kPushRm,    // push r/m
        kPopReg,    // pop rm
        kLeave,     // esp <- ebp, pop ebp
        kCdq,       // edx <- eax's sign
        kNop,
        // With flags (Jit::flagsOps: where the host has LAHF). `alu` is
        // the operation: 0-7 ADD OR ADC SBB AND SUB XOR CMP, 8 TEST, 9
        // INC, 10 DEC, 11 SHL, 12 SHR, 13 SAR (32 bits, by imm 1 to 31),
        // 14 NEG, 15 NOT (no flags); `form` the operands: 0 r/m, reg; 1
        // reg, r/m; 2 the accumulator, imm; 3 r/m, imm (INC, DEC, NEG and
        // NOT: r/m).
        kAlu,
        kSetcc,       // r/m (a byte) <- the condition cc
        kImul,        // reg <- reg * r/m (form 1), or r/m * imm (form 3): size 2 or 4
        kMulWide,     // edx:eax <- eax * r/m, signed if cc
        kDoubleShift, // SHLD (SHRD if cc) of r/m, reg by imm (1 to 31)
        // Going elsewhere (a block's last): Jcc on `cc`, and the relative
        // JMP and CALL (to imm past the end), JMP and CALL to r/m, RET imm.
        kJcc,
        kJmp,
        kCallRel,
        kJmpRm,
        kCallRm,
        kRet,
        // The x87 unit on Cpu::fpu's doubles, as the handlers have them
        // (SSE2's double arithmetic, which theirs compiles to; precision
        // control's 24 bits by way of float). `size` 4 or 8 for a memory
        // operand's; `form` 1 for one that's an integer (`size` 2 or 4);
        // `alu` the operation (0 ADD, 1 MUL, 4 SUB, 5 SUBR, 6 DIV, 7
        // DIVR); `cc` how many to pop after; `rm` st(i)'s i.
        kFLoad,         // push the memory operand
        kFLoadSt,       // push st(i)
        kFStore,        // the memory operand <- st(0)
        kFStoreSt,      // st(i) <- st(0)
        kFArith,        // st(0) <- st(0) op the memory operand
        kFArithSt0,     // st(0) <- st(0) op st(i)
        kFArithSti,     // st(i) <- st(i) op st(0)
        kFxch,          // st(0) <-> st(i)
        kFCom,          // FCOM/FCOMP: st(0) against the memory operand (mem), st(i), or 0 (alu), into the status word
        kFnstswAx,      // AX <- the status word, with top
        kFSign,         // st(0)'s sign turned over (alu 0), or cleared (1)
        kFConstant,     // push 0 or 1 (alu)
        kFRoot,         // st(0) <- its square root
        kFStoreInteger, // the memory operand (4 bytes) <- st(0), rounded as the control word says
        kFldcw,         // the control word <- the memory operand
        kFnstcw,        // the memory operand <- the control word
    };
    /** An instruction to compile: what it becomes, and its decoded operands. */
    struct Op {
        Kind kind = Kind::kCall;
        uint8_t size = 4;
        uint8_t length = 0;
        uint8_t reg = 0;
        uint8_t rm = 0;
        uint8_t scale = 0;
        uint8_t alu = 0;
        uint8_t form = 0;
        uint8_t cc = 0;
        int8_t base = -1;
        int8_t index = -1;
        bool mem = false;
        bool fs = false;
        bool keepsControl = false; // kCall's handler leaves the x87 control word as it is
        bool keepsTop = false;     // and the top of its stack
        uint32_t disp = 0;
        uint32_t imm = 0;
        uint32_t start = 0;            // its address
        const void *handler = nullptr; // for kCall
        const void *entry = nullptr;   // its Cached, for kCall
    };
    /**
     * Code for a block of `count` instructions, ending at `end` (where eip
     * goes on if the last doesn't say), with `entries` (the Cpu's decoded
     * instructions, `entrySize` bytes each) copied for the handlers it calls
     * and for the count's record: the code depends on nothing in the table,
     * so it stays good while the bytes it was made from are.
     * @param top The x87 unit's top, and `control` its control word, as the
     *        block is about to be run with: it's made for those, and slower
     *        with others.
     * @return The code; nullptr if there's no room (reset() makes it) or no
     *         buffer.
     */
    const uint8_t *compile(const Op *ops, int count, uint32_t end, const void *entries, size_t entrySize, uint8_t top,
                           uint16_t control);
    /** Says the bytes some code was made from have changed: what jumps to it looks for its block again. */
    void forget(const uint8_t *code);
    /** Runs code compile() made, for the Cpu. */
    void run(void *cpu, const uint8_t *code) const { _entry(cpu, code); }
    /**
     * Forgets all the code made (none may be running): the generation moves
     * on, so code kept from an older one is known to be gone.
     */
    void reset();
    /** 1 at first, and one more at each reset(). */
    uint32_t generation() const { return _generation; }
    /**
     * What the dispatch knows of the block in table slot `slot`: where it
     * starts, and its code (nullptr: none to run), whose bytes were last
     * checked in code epoch `epoch`. The Cpu sets it as it checks, makes and
     * runs blocks; reset() takes all the code away.
     */
    void setEntry(uint32_t slot, uint32_t start, uint32_t epoch, const uint8_t *code);

private:
    struct BlockCompiler;
    Layout _layout;
    uint8_t *_base = nullptr;
    size_t _size = 0;
    size_t _used = 0;
    size_t _bodyStart = 0;
    // The code seldom run (faults, writes to code, links not made yet), and
    // the blocks' other versions (Jit::compile's `top` and `control`), are in
    // parts of the buffer of their own, filled as the first is: out of the
    // way of the code that runs.
    size_t _coldStart = 0;
    size_t _coldUsed = 0;
    size_t _otherStart = 0;
    size_t _otherUsed = 0;
    uint32_t _generation = 1;
    const uint8_t *_dispatch = nullptr; // where a block's code goes that doesn't know the next
    const uint8_t *_back = nullptr;     // back to runCached
    const uint8_t *_bytes = nullptr;    // Layout::runFromBytes, called
    // The dispatch's index of the table, 8 bytes a slot, so it stays in the
    // processor's caches where the table doesn't.
    struct Entry {
        uint32_t start = 0xffffffffu;
        uint32_t code = 0; // an offset into the buffer
    };
    std::vector<Entry> _index;
    // An exit to a known address: a jump to the code there once the
    // dispatch has found it, and until then to code that asks it to.
    struct Link {
        uint8_t *jump;       // its offset's place
        const uint8_t *asks; // where it goes until then
        uint32_t next;       // another to the same code, in the data; 0: none
        uint32_t unused;
    };
    static void linkTo(Jit *jit, Link *link, const uint8_t *code);
    Header &header(const uint8_t *code) const;
    // The blocks' headers, their copies of their decoded instructions, and
    // their links, after the code in the same memory (the code reads the
    // headers by their distance from it): writing next to code that runs
    // costs the processor dearly. Filled in order like the buffer, and
    // forgotten with it.
    uint8_t *_data = nullptr;
    size_t _dataUsed = 0;
    void (*_entry)(void *, const uint8_t *) = nullptr;
    [[maybe_unused]] void *_unwind = nullptr; // what was registered, to take back (where there's a JIT)
};

} // namespace reluva::x86
