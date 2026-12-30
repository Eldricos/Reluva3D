// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// Which back end makes the code: AArch64's (jit_arm64.cpp) on Linux and
// macOS, else x86-64's (jit.cpp), where that runs.
#if defined(__aarch64__) && (defined(__linux__) || defined(__APPLE__))
#define RELUVA_JIT_ARM64 1
#endif

namespace reluva::x86 {

/**
 * Native code for the decoded-instruction cache's blocks (Cpu::runCached),
 * on x86-64 Windows, Linux and macOS, and on AArch64 Linux and macOS
 * (fewer made there: see jit_arm64.cpp). The commonest instructions (moves, LEA,
 * PUSH, POP, the arithmetic of Kind::kAlu, jumps, calls and returns, the
 * commonest x87 ones) become the host's own instructions, on the emulated
 * registers and memory where the Cpu keeps them; every other is a direct
 * call to its handler, as the interpreter's loop would make it. Either way
 * an instruction does what its handler does, step for step: the registers
 * it writes and in what order, the memory check and the note of writes to
 * code pages; so the two agree to the instruction, and a fault leaves the
 * same state.
 *
 * The emulated eip and the instruction's start (for faults) are stored
 * only where something reads them: before each handler called, at a
 * fault, and at the block's end.
 *
 * A block's code ends in a jump to the dispatch, which does what
 * runCached's loop does between blocks where all is ready: unless the run
 * is over (eip at its return address or a native), or asked to stop, it
 * finds the next block, and if that's there with its bytes unchanged
 * since checked (the code epoch), made in this generation and within the
 * instruction limit, counts it and jumps to its code. A native function
 * at eip is called from there too (Layout::callNative), and the dispatch
 * goes on after it. Anything else goes back to runCached, which sees to it.
 * Where it can, a block's exit skips the dispatch's lookup for a link to
 * the code it found there last: by its address where that's known, by the
 * address the exit takes where it isn't (an inline cache), and for RET by
 * the guess at its return address that the call made code ran left.
 *
 * The code lives in one buffer of executable memory, which says how to
 * unwind through it (C++ exceptions, the faults, pass through it):
 * RtlAddFunctionTable on Windows, __register_frame elsewhere. Every block's
 * code runs in the frame its entry made (on x86-64 rbx the Cpu, r12 the
 * memory, r13 the code pages' marks, 32 bytes of argument space; on
 * AArch64 x19, x20 and x21); the dispatch leaves it through that frame's
 * epilogue.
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
     * Whether SSE's arithmetic can be made (SimdOp::kXmmArith): the host's
     * MXCSR has DAZ, which the Pentium 4's has, and the process isn't
     * translated, where switching MXCSR around it was the slower.
     */
    static bool simdArithmetic();
    /** Whether this process runs translated, under Rosetta 2 on Apple's processors. */
    static bool translated();

    /** Where the Cpu keeps what the code reads and writes. */
    static constexpr uint32_t kWriting = 0x100;
    struct Layout {
        // offsets into the Cpu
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
        // Cpu::fpu's MMX registers, their marks and the exact integers'
        size_t fpuMm;
        size_t fpuMmDouble;
        size_t fpuMmValid;
        size_t fpuExactValid;
        // Cpu::sse's, and two words for the host's MXCSR while the guest's
        // modes are in it (Kind::kSimd); a byte of what SSE the processor
        // runs now (0 none, 1 SSE, 2 SSE2 too)
        size_t xmm;
        size_t mxcsr;
        size_t hostMxcsr;
        size_t mxcsrScratch;
        size_t simdLevel;
        const uint8_t *memory; // its memory
        const uint8_t *pages;  // a byte per page, nonzero where code was cached
        uint32_t span;         // the memory's size less the first page (Cpu::valid)
        uint32_t low;          // where that begins: 4096, or 0 for a DOS program's (span then the whole size)
        // Throws the fault for an access outside memory: (cpu, address,
        // size, with kWriting for a store).
        void (*memoryFault)(void *, uint32_t, uint32_t);
        // For going from block to block (Jit::compile's dispatch): offsets
        // into the Cpu of the count run, the block counted (its instructions,
        // their count and its start),
        // the stop flag (a byte), and the run's return address, where
        // natives start and the count's limit (runCached's);
        size_t executed;
        size_t countingOps;
        size_t countingCount;
        size_t countingStart;
        size_t stop;
        size_t runReturn;
        size_t runNative;
        size_t runEnd;
        // Where the natives are (from here up), and what runs one at eip
        // (Cpu::callNative's way), giving whether to go on (0: the run
        // stops for the thread to yield).
        uint32_t nativeBase;
        int (*callNative)(void *);
        // the blocks (Cpu::Block, `blockSize` bytes each, `blockMask` + 1 of
        // them, a power of two, in pairs, by Cpu::slotOf: eip * 0x9e3779b1's
        // top bits, the low one cleared: a block is in either of the pair).
        const uint8_t *blocks;
        uint32_t blockSize;
        uint32_t blockMask;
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
        kMovRegImm, // rm <- imm (1 or 4)
        kLea,       // reg <- the address
        kPushReg,   // push rm
        kPushImm,   // push imm
        kPopReg,    // pop rm
        kMovExtend, // reg (`form` bytes, 2 or 4) <- r/m (`size`, 1 or 2), sign-extended if `cc`
        kLeave,     // esp <- ebp, pop ebp
        kCdq,       // edx <- eax's sign
        kFchs,      // st(0) <- -st(0)
        kFabs,      // st(0) <- |st(0)|
        // With flags (Jit::flagsOps: where the host has LAHF). `alu` is
        // the operation: 0-7 ADD OR ADC SBB AND SUB XOR CMP, 8 TEST, 9
        // INC, 10 DEC, 11 SHL, 12 SHR, 13 SAR (32 bits, by imm 1 to 31,
        // or by CL); `form` the operands: 0 r/m, reg; 1 reg, r/m; 2 the
        // accumulator, imm; 3 r/m, imm (INC and DEC: r/m); 4 r/m, CL (the
        // shifts). Sizes 1, 2 and 4.
        kAlu,
        kImul,  // reg <- reg * r/m (32 bits), or r/m * imm if `form`; CF and OF, the rest kept
        kSetcc, // r/m (a byte) <- whether `cc` holds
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
        // operand's; `alu` the operation (0 ADD, 1 MUL, 4 SUB, 5 SUBR, 6
        // DIV, 7 DIVR); `cc` 1 to pop after; `rm` st(i)'s i.
        kFLoad,     // push the memory operand
        kFLoadInt,  // push the memory operand's 32-bit integer
        kFLoadSt,   // push st(i)
        kFStore,    // the memory operand <- st(0)
        kFStoreSt,  // st(i) <- st(0)
        kFArith,    // st(0) <- st(0) op the memory operand
        kFArithSt0, // st(0) <- st(0) op st(i)
        kFArithSti, // st(i) <- st(i) op st(0)
        kFxch,      // st(0) <-> st(i)
        kFCom,      // FCOM/FCOMP: st(0) against the memory operand (mem) or st(i), into the status word
        kFnstswAx,  // AX <- the status word, with top
        // MMX, SSE and SSE2 on the host's SSE2 (Jit::compile has which):
        // `alu` the SimdOp, `form` its opcode, `imm` its prefix (0, 66, F3
        // or F2), `size` the memory operand's bytes, `cc` 1 for one that
        // must be 16-aligned and 2 for SSE2's. When the instruction can't
        // run so (it would fault, or it's not the commonest case), it
        // calls its handler, `handler` and `entry` as for kCall.
        kSimd,
    };
    /** What a Kind::kSimd is. */
    enum SimdOp : uint8_t {
        kXmmToReg,   // xmm <- xmm/m (a move, or `form` 54-57 or EF's logic)
        kXmmFromReg, // xmm/m <- xmm
        kMovss,      // MOVSS: `form` 10 to the register, 11 from it
        kXmmArith,   // ADD, SUB, MUL, DIV, MIN, MAX, SQRT of floats or doubles, packed or one
        kMmx,        // MOVD, MOVQ, the logic, PADD and PSUB of bytes, words and doublewords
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
        uint32_t disp = 0;
        uint32_t imm = 0;
        uint32_t start = 0;            // its address
        const void *handler = nullptr; // its handler, which kCall calls (and a kind a back end doesn't make)
        const void *entry = nullptr;   // its Cached, for the handler
    };
    /**
     * Code for a block of `count` instructions (after a 16-byte header: the
     * address of its copy of the entries, and their count, which the
     * dispatch and the links read for the count's record), ending at `end`
     * (where eip goes on if the last doesn't say), with `entries` (the Cpu's
     * decoded instructions, `entrySize` bytes each) copied for the handlers
     * it calls and for the count's record: the code depends on nothing in
     * the table, so a jump to it stays good while the bytes it was made from
     * are (the code epoch).
     * @return The code; nullptr if there's no room (reset() makes it) or no
     *         buffer.
     */
    const uint8_t *compile(const Op *ops, int count, uint32_t end, const void *entries, size_t entrySize);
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
     * starts, the code epoch its bytes were last checked in, its code
     * (nullptr: none to run) and its count. The Cpu sets it as it checks,
     * makes and runs blocks; reset() takes all the code away.
     */
    void setEntry(uint32_t slot, uint32_t start, uint32_t epoch, const uint8_t *code, uint32_t count);

private:
    Layout _layout;
    uint8_t *_base = nullptr;
    size_t _size = 0;
    size_t _used = 0;
    size_t _bodyStart = 0;
    uint32_t _generation = 1;
    const uint8_t *_dispatch = nullptr; // where each block's code goes at its end
    // The dispatch's index of the table, 16 bytes a slot: a 32nd of the
    // blocks' size, so it stays in the processor's caches where the table
    // doesn't (reading the table took half the dispatch's time).
    struct Entry {
        // code: an offset into the buffer
        uint32_t start = 0xffffffffu;
        uint32_t epoch = 0;
        uint32_t code = 0;
        uint32_t count = 0;
    };
    std::vector<Entry> _index;
    // The blocks' copies of their decoded instructions, and their exits'
    // links (where the exit last found its code: the code epoch then,
    // 0xffffffff for none yet, the address, and the code), apart from the
    // code: writing next to code that runs costs the processor dearly.
    // Filled in order like the buffer, and forgotten with it. An exit to a
    // known address checks the epoch alone; an indirect one (JMP and CALL
    // to r/m, RET) the address too, the last one it went to (an inline
    // cache).
    struct Link {
        uint32_t epoch = 0xffffffffu;
        uint32_t target = 0;
        const uint8_t *code = nullptr;
    };
    // The return addresses of the calls made code ran, the latest on top,
    // each with the link to the code after its call (the calling block's
    // second): a RET to the address on top goes by its link. Only a guess,
    // checked against the address the RET takes: calls the loop runs push
    // none, and a thread switch or longjmp leaves it out of step, which
    // costs a RET its guess and no more.
    static constexpr uint32_t kReturns = 32;
    struct Predicted {
        uint32_t address = 0xffffffffu;
        uint32_t unused = 0;
        const Link *link = nullptr;
    };
    struct Returns {
        uint32_t top = 0;
        uint32_t unused[3] = {};
        Predicted entries[kReturns];
    };
    Returns _returns;
    std::vector<uint8_t> _data;
    size_t _dataUsed = 0;
    void (*_entry)(void *, const uint8_t *) = nullptr;
    [[maybe_unused]] void *_unwind = nullptr; // what was registered, to take back (where there's a JIT)
};

} // namespace reluva::x86
