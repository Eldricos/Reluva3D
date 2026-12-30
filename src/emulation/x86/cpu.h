// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "common/types.h"

#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace reluva::x86 {

/**
 * Memory straight from the system (mmap, VirtualAlloc), which gives it
 * zeroed, a page at a time as it's first touched.
 */
///@{
void *allocatePages(size_t bytes);
void freePages(void *p, size_t bytes);
///@}
/**
 * Zeroes `bytes` from `p`, in memory allocatePages() gave, as memset
 * would. On Linux a large run's whole pages go back to the system, which
 * gives them zeroed again when they're next touched, so a large block made
 * and never used takes none of the host's memory.
 */
void zeroPages(void *p, size_t bytes);

/**
 * An allocator of such memory: elements made without a value are left as
 * the zeros they already are, so a large memory costs only what's used.
 */
template<typename T>
struct PageAllocator {
    /** What a standard container needs of an allocator; allocate() throws std::bad_alloc on failure. */
    ///@{
    using value_type = T;
    PageAllocator() = default;
    template<typename U>
    PageAllocator(const PageAllocator<U> &) {}
    T *allocate(size_t n) {
        if (void *p = allocatePages(n * sizeof(T)))
            return static_cast<T *>(p);
        throw std::bad_alloc();
    }
    void deallocate(T *p, size_t n) { freePages(p, n * sizeof(T)); }
    template<typename U>
    void construct(U *) noexcept {} // zero already
    template<typename U, typename... Args>
    void construct(U *p, Args &&...args) {
        ::new (static_cast<void *>(p)) U(std::forward<Args>(args)...);
    }
    template<typename U>
    bool operator==(const PageAllocator<U> &) const {
        return true;
    }
    ///@}
};
/** The emulated memory: zero where nothing was written, costing only the pages used. */
using Memory = std::vector<uint8_t, PageAllocator<uint8_t>>;

class Jit;
struct CpuProfile;

/**
 * A 32-bit x86 processor, interpreted (written from Intel's published
 * instruction set reference), for running native game code (Windows DLLs
 * built for the Pentium of their day) on any machine: the integer
 * instructions, the x87 floating point unit, and the few system ones such
 * code uses. Its memory is one flat arena from address 0; the first page
 * is left unmapped so that null pointers fault. DOS programs have
 * interrupts, ports and segment bases besides (setDos).
 *
 * Native code (the engine's functions, stand-ins for the system's) runs at
 * reserved addresses: a call there runs a C++ function instead, which
 * reads its arguments from the stack and sets the return value.
 */
class Cpu {
public:
    /** The general registers, in the instruction set's numbering: reg's indexes. */
    enum Reg { EAX, ECX, EDX, EBX, ESP, EBP, ESI, EDI };
    // EFLAGS bits.
    static constexpr uint32_t CF = 1u << 0;
    static constexpr uint32_t PF = 1u << 2;
    static constexpr uint32_t AF = 1u << 4;
    static constexpr uint32_t ZF = 1u << 6;
    static constexpr uint32_t SF = 1u << 7;
    static constexpr uint32_t TF = 1u << 8;
    static constexpr uint32_t IF = 1u << 9;
    static constexpr uint32_t DF = 1u << 10;
    static constexpr uint32_t OF = 1u << 11;
    static constexpr uint32_t kPageSize = 4096;

    /**
     * How many native functions there's room for, unless it's asked for
     * otherwise: enough for a host's libraries, not for every library at once
     * (docs/common/x86/windows.md#the-budget-of-natives).
     */
    static constexpr uint32_t kUsualNatives = 4096;
    /** Room for every library Reluva stands in for at once, with a fifth to spare. */
    static constexpr uint32_t kMostNatives = 2 * kUsualNatives;

    /**
     * `memorySize` bytes of memory (a multiple of 4096), the top of it the
     * natives' reserved range (nativeBase()). The environment variable
     * RELUVA_NO_JIT, set, turns jitOn off.
     * @param maxNatives How many functions addNative() has room for. The
     *        range is that much larger, and the program's memory smaller.
     */
    explicit Cpu(uint32_t memorySize, uint32_t maxNatives = kUsualNatives);
    ~Cpu();

    // Memory.

    /** The whole memory, and its size in bytes. */
    ///@{
    Memory &memory() { return _memory; }
    uint32_t memorySize() const { return uint32_t(_memory.size()); }
    ///@}
    /**
     * Whether `size` bytes from `address` are in memory, past the first
     * page: [4096, size). One compare, as each instruction's load and store
     * asks (an address below 4096 wraps to past every span).
     */
    RELUVA_FORCE_INLINE bool valid(uint32_t address, uint32_t size) const {
        return uint64_t(uint32_t(address - kPageSize)) + size <= _span;
    }
    /**
     * Reads and writes for native code (no fault: out of range reads 0,
     * writes are dropped; check valid() first where it matters). The
     * writes are noted as instructions' are (noteWrite).
     */
    ///@{
    uint8_t read8(uint32_t a) const { return valid(a, 1) || liveFirstPage(a, 1) ? _memory[a] : 0; }
    uint16_t read16(uint32_t a) const;
    uint32_t read32(uint32_t a) const;
    void write8(uint32_t a, uint8_t v) {
        if (valid(a, 1) || liveFirstPage(a, 1)) {
            notePageWrite(a);
            _memory[a] = v;
        }
    }
    void write16(uint32_t a, uint16_t v);
    void write32(uint32_t a, uint32_t v);
    ///@}
    /** The NUL-terminated string at `address`, cut at `max` characters or where memory ends. */
    std::string string(uint32_t address, size_t max = 4096) const;
    /**
     * Copies `text` and a NUL into memory at `address` (at most `size`
     * bytes in all, the text cut short to fit).
     * @return False, writing nothing, if the `size` bytes aren't all in memory.
     */
    bool writeString(uint32_t address, std::string_view text, uint32_t size);

    // SavedState.

    std::array<uint32_t, 8> reg{};
    uint32_t eip = 0;
    uint32_t eflags = 0x202;
    /** EFLAGS, as a whole (the interface main's engines use; eflags is it). */
    ///@{
    uint32_t flags() const { return eflags; }
    void setFlags(uint32_t v) { eflags = v; }
    ///@}
    uint32_t fsBase = 0; // the FS segment's base (Windows' thread information block)
    // The segment registers' selectors, as Windows sets them, in the
    // instruction set's order: ES, CS, SS, DS, FS, GS. The model is flat, so
    // loading one changes nothing but the selector held (FS keeps its base).
    std::array<uint16_t, 6> sreg{0x23, 0x1b, 0x23, 0x23, 0x3b, 0};
    /**
     * The x87 unit: its eight registers as a stack (st(i) is regs[(top + i) & 7]),
     * kept as doubles: Windows programs run it at 53-bit precision.
     */
    struct Fpu {
        std::array<double, 8> regs{};
        uint8_t top = 0;
        uint8_t tags = 0xff; // a bit set for each empty register
        uint16_t control = 0x027f;
        uint16_t status = 0;
        // A 64-bit integer loaded with FILD, kept exactly alongside its
        // double (which can't hold every one), so that FISTP stores it back
        // unchanged: programs copy memory 8 bytes at a time that way. A
        // bit set in exactValid for each register holding one.
        std::array<int64_t, 8> exact{};
        uint8_t exactValid = 0;
        // The MMX registers: MMi is the 64-bit mantissa of physical register
        // i, as on the Pentium MMX. A register an MMX instruction wrote (or
        // FRSTOR loaded) keeps its 64 bits here; they hold while the double
        // at regs[i] still has the bits it had then (mmDouble), else the
        // mantissa is worked out from the double. A bit set in mmValid for
        // each register holding one.
        std::array<uint64_t, 8> mm{};
        std::array<uint64_t, 8> mmDouble{};
        uint8_t mmValid = 0;
    } fpu;
    /**
     * The MMX register `i` (0-7) as an MMX instruction would read it, and
     * written as one would: the exponent and sign set (a NaN to the x87),
     * the stack top 0 and every register tagged valid.
     */
    ///@{
    uint64_t mmRead(int i) const;
    void mmWrite(int i, uint64_t v);
    ///@}
    /**
     * The SSE unit: its eight 128-bit registers, each as four dwords from
     * the lowest, and MXCSR, as a thread starts with it (all exceptions
     * masked, rounding to nearest).
     */
    struct Sse {
        std::array<std::array<uint32_t, 4>, 8> xmm{};
        uint32_t mxcsr = 0x1f80;
    } sse;
    /**
     * A thread's registers, flags, x87 unit and FS base (context(), for
     * threads that take turns at their Sleep); and, for threads switched at
     * any instruction (saveContext()), its segment selectors and where its
     * runs are: their depth, limit, and the run loop's own state.
     */
    struct Context {
        std::array<uint32_t, 8> reg{};
        uint32_t eip = 0;
        uint32_t eflags = 0x202;
        uint32_t fsBase = 0;
        Fpu fpu;
        Sse sse;
        std::array<uint16_t, 6> sreg{0x23, 0x1b, 0x23, 0x23, 0x3b, 0};
        int depth = 0;
        int jitDepth = 0;
        const void *runs = nullptr;
        uint64_t limitAt = 0;
        uint32_t instructionStart = 0;
        std::string abort;
        bool yield = false;
        struct {
            uint32_t returnAddress = 0;
            uint32_t nativeStart = 0;
            uint64_t end = 0;
        } run;
        struct {
            const void *ops = nullptr;
            uint32_t count = 0;
            uint32_t start = 0;
        } counting;
    };

    // Native code.

    /**
     * A C++ function run when the emulated code calls the address
     * addNative() gave it: it reads arguments with arg(), sets reg[EAX]
     * (and EDX, or pushes onto the FPU stack) for its result, and returns
     * how many bytes of arguments to pop on return (stdcall), 0 for cdecl.
     */
    using Native = std::function<uint32_t(Cpu &cpu)>;
    /**
     * The address a native function is called at (in a reserved range at
     * the top of memory, which holds HLT instructions).
     * @param name For logs, nativeName() and setWritesTracked().
     * @return If the range is full, with a warning, an address whose
     *         call stops the run naming the natives there was no room for.
     */
    uint32_t addNative(std::string name, Native fn);
    /** How many natives addNative() has given out, and how many it has room for (the constructor's maxNatives). */
    ///@{
    uint32_t nativeCount() const { return uint32_t(_natives.size()); }
    uint32_t maxNatives() const { return _maxNatives; }
    ///@}
    /** The names of the natives addNative() had no room for, in order. */
    const std::vector<std::string> &nativesRefused() const { return _nativesRefused; }
    /**
     * Natives may write memory directly, so after one runs the cached
     * blocks check their code again; unless it's marked as one that writes
     * nothing but through write8/16/32 and writeString or what it tells
     * noteWrite (or nothing at all): the commonest, memcpy, operator new
     * and the like, which would otherwise make every block check itself
     * again. Marks every native of that name.
     */
    void setWritesTracked(const std::string &nativeName);
    /** Tells the cache that native code wrote these bytes: blocks of code on their pages are checked again. */
    void noteWrite(uint32_t address, uint32_t size);
    /**
     * A function that runs a program's own in its place (replaceFunction):
     * it reads the arguments with arg() and sets the registers the
     * function's callers read, as a native does, and gives false to have
     * the program's own code run that time instead (a case it doesn't do as
     * the program does). It mustn't call back into the program.
     */
    using ReplacedFn = bool (*)(Cpu &cpu);
    /**
     * Runs the program's function at `address` as `fn`, while its `length`
     * bytes stay as they are now; once they've changed, its own code runs.
     * Only a call or jump to `address` runs `fn`: code running on into it
     * runs its own.
     * @param name For the counts.
     * @param popBytes What the function's return pops: 0 for cdecl.
     * @return False, replacing nothing, if the bytes aren't all in memory.
     */
    bool replaceFunction(uint32_t address, uint32_t length, std::string name, ReplacedFn fn, uint32_t popBytes = 0);
    /** How many times each native function has been called, by name (those called at least once). */
    std::vector<std::pair<std::string, uint64_t>> nativeCallCounts() const;
    /** The name of the native function at `address`, or null if it isn't one. */
    const std::string *nativeName(uint32_t address) const;
    /** Where the reserved range begins: memory below it is the program's. */
    uint32_t nativeBase() const { return _nativeBase - kNativeStride; }
    /** From a native function: its n'th argument (from 0) on the stack. */
    uint32_t arg(int n) const { return read32(reg[ESP] + 4 + 4 * uint32_t(n)); }
    /** Pushes onto and pops from the FPU stack (float results). */
    ///@{
    void fpuPush(double v);
    double fpuPop();
    ///@}

    // Running.

    /**
     * Calls the emulated function at `address` with `args` pushed (cdecl
     * or stdcall), returning EAX in `result`; fails on a fault (bad memory,
     * division by zero, an instruction not implemented...), naming where.
     * Native functions may call() back in.
     */
    Error call(uint32_t address, const std::vector<uint32_t> &args, uint32_t &result);
    /**
     * Asks a run on another thread to stop: it ends with an error ("stopped")
     * at the next instruction. Safe to call from any thread.
     */
    void requestStop() { _stop.fetch_or(kStopAsked, std::memory_order_relaxed); }
    /** Lets code run again after requestStop: for a call made once a run has stopped. */
    void clearStop() { _stop.fetch_and(uint8_t(~kStopAsked), std::memory_order_relaxed); }
    // Whether instructions run through the decoded-instruction cache (on by
    // default; off runs each from its bytes, as a check).
    bool cacheOn = true;
    /**
     * Whether 0f `op` is an MMX, SSE, SSE2, SSE3 or 3DNow! instruction, or
     * undefined among them, whatever its prefix.
     */
    static constexpr bool simdOpcode(uint8_t op) {
        return (op >= 0x0d && op <= 0x0f) || (op >= 0x10 && op <= 0x18) || (op >= 0x28 && op <= 0x2f) ||
               (op >= 0x50 && op <= 0x7f) || op == 0xae || (op >= 0xc2 && op <= 0xc6) || op >= 0xd0;
    }
    /**
     * Where the code epoch (a count, 32 bits, that blocks and the Jit's
     * links are stamped with) is taken back to 1, well before it could
     * come round to a stale stamp: every block's bytes are then checked
     * again and the Jit's code made afresh, at the next point no native
     * code is running. About a million a second in Jedi Knight: an hour or
     * so of play. Lower in tests, to make it happen.
     */
    uint32_t codeEpochRenewal = 0xf0000000u;
    /** The code epoch as it is (codeEpochRenewal). */
    uint32_t codeEpoch() const { return _codeEpoch; }
    // Whether the cache's blocks run as native code (jit.h) where that can
    // be made; off, its loop calls each instruction's handler. Both run the
    // same handlers, so they agree to the instruction.
    bool jitOn = true;
    /** Stops a run with an error after this many more instructions (0: never). */
    void setInstructionLimit(uint64_t limit) { _limit = limit; }
    // Reads in the first page give 0 rather than faulting, as Windows 95
    // and 98 let programs read low memory (writes still fault).
    bool readableFirstPage = false;
    // The cache's native code (jit.h) leaves FLD st(i), FST st(i) and FXCH
    // to their handlers, which keep FILD's exact integers and MMX values
    // with their registers (Fpu::exact, Fpu::mm). For programs that copy
    // memory through the x87 unit, or use MMX.
    bool exactX87 = false;
    // The native code leaves SSE's arithmetic to its handlers (SseLanes'),
    // rather than the host's own instructions, which are the same to the
    // bit wherever they've been compared: a check for a host where they
    // aren't. Read when blocks are made. Set too by RELUVA_EXACT_SIMD.
    bool exactSimd = false;
    // CPUID reports MMX (EDX bit 23); the model is 4, the Pentium MMX's,
    // either way. Off by default: programs then take their non-MMX paths.
    // The MMX instructions run either way.
    bool reportMmx = false;
    // The processor CPUID reports in place of that Pentium (cpu_profile.h),
    // reportMmx then not looked at; null for the Pentium. Not owned.
    const CpuProfile *cpuProfile = nullptr;
    // Whether the system saves the SSE registers between threads (CR4's
    // OSFXSR and OSXMMEXCPT): Windows 98 and 2000 on do. Without it SSE
    // faults, as with a processor that hasn't it; FXSAVE then leaves them
    // out. Off for DOS, whose extenders never set it.
    bool osSavesSse = false;
    // Called when an instruction stores into [watchStart, watchEnd); for
    // finding what changes memory (a debugging aid; instructions run one
    // at a time while it's set).
    uint32_t watchStart = 0;
    uint32_t watchEnd = 0;
    std::function<void(Cpu &cpu, uint32_t address, uint32_t value, int size)> onWatchedStore;
    /**
     * Gives the bytes in [start, start + bytes) to a device, as the VGA's
     * planes behind its window: an instruction's loads and stores there
     * call it a byte at a time, not memory, and instructions run one at a
     * time while it's set. A size of 0 gives them back to memory.
     */
    void setDeviceMemory(uint32_t start, uint32_t bytes, std::function<uint8_t(uint32_t offset)> load,
                         std::function<void(uint32_t offset, uint8_t value)> store);
    // Called before each native function runs, with its name; for logs.
    std::function<void(Cpu &cpu, const std::string &name)> nativeTrace;
    /** The instructions run so far. */
    uint64_t executed() const { return _executed; }

    /**
     * Where the instructions went since setCounting(true), for choosing
     * what to make faster (docs/common/x86/cpu.md#counting-where-the-instructions-go).
     * The counts are only written: nothing in a run reads them.
     */
    struct Counts {
        /** An instruction the cache runs from its bytes, by its prefixes and opcode. */
        struct Opcode {
            // "66 0f a4", "f7 /6" (ModRM's reg field), "d9 fa" (an x87 one's whole ModRM, on registers)
            std::string bytes;
            uint64_t runs = 0;
            uint64_t ending = 0; // of them, those ending their block
        };
        uint64_t executed = 0; // executed()'s rise: the sum of the next four
        uint64_t stepped = 0;  // one at a time (step): the cache off, a trace or a watch set
        uint64_t looped = 0;   // by the cache's loop over a block's handlers
        uint64_t jitted = 0;   // in the cache's blocks as native code (jit.h)
        uint64_t stopped = 0;  // counted where a run stopped (requestStop, the instruction limit) but not run
        // Of those looped and jitted, those run from their bytes (Cpu::execute), and
        // of them those that ended their block; by opcode, the most run first.
        uint64_t fromBytes = 0;
        uint64_t fromBytesEnding = 0;
        std::vector<Opcode> opcodes;
        // The blocks decoded, by their last instruction: one that goes
        // elsewhere, one run from its bytes that may, or none (the block full).
        uint64_t blocksByJump = 0;
        uint64_t blocksByFromBytes = 0;
        uint64_t blocksFull = 0;
        uint64_t blocksCompiled = 0; // made native code
        // Calls to each native function by name, the most called first
        // (ties in addNative()'s order), and their sum.
        std::vector<std::pair<std::string, uint64_t>> natives;
        uint64_t nativeCalls = 0;
        /** A stretch of code the samples fell in: each sampled address within kStretchGap of the last. */
        struct Stretch {
            uint32_t first = 0; // the first and last addresses sampled
            uint32_t last = 0;
            uint64_t samples = 0;
        };
        // Where eip was every kSampleEvery instructions, the stretch most
        // sampled first (ties by address), and the samples taken.
        std::vector<Stretch> stretches;
        uint64_t samples = 0;
    };
    // A prime, so a loop whose length divides a round number isn't sampled
    // at one place only.
    static constexpr uint32_t kSampleEvery = 9973;
    // Sampled addresses further apart than this start another stretch.
    static constexpr uint32_t kStretchGap = 64;
    /**
     * Starts counting from zero, or stops and forgets the counts. Off unless
     * asked for, or the environment variable RELUVA_COUNT is set (not to 0)
     * when the Cpu is made.
     */
    void setCounting(bool on);
    bool counting() const { return _tally != nullptr; }
    /** The counts so far; all zero when not counting. */
    Counts counts() const;
    /**
     * counts() as text, for the log: what each path ran, the `top` opcodes
     * run from their bytes and natives called most. Empty when not counting.
     * @param program What ran, to head it ("nfs3.exe").
     */
    std::string countsReport(std::string_view program, size_t top = 20,
                             const std::function<std::string(uint32_t)> &where = {}) const;
    /**
     * The thread running, for switching between the program's threads: its
     * registers, flags, x87 unit and FS base only.
     */
    ///@{
    Context context() const;
    void setContext(const Context &c);
    /** Whether the profile reports FXSAVE and FXRSTOR (CPUID's FXSR). */
    bool runsFxsr() const;
    /**
     * The 512 bytes FXSAVE stores for a context's x87, MMX and SSE state
     * (the SSE registers only if osSavesSse), as in a CONTEXT's
     * ExtendedRegisters.
     */
    void fxsaveArea(const Context &c, uint8_t *area) const;
    /** FXRSTOR's load of such 512 bytes, MXCSR's reserved bits dropped, the SSE registers only if osSavesSse. */
    void loadFxsaveArea(const uint8_t *area);
    /** FSAVE's 108 bytes for an x87 unit (the 32-bit layout), as in a CONTEXT's FloatSave; and FRSTOR's load of them. */
    static void fsaveArea(const Fpu &fpu, uint8_t *area);
    void loadFsaveArea(const uint8_t *area);
    ///@}
    /**
     * Runs from the current state (a thread switched in) until a native
     * function yields (yield()), or the run fails.
     */
    Error resume();
    /**
     * Ends the run resume() began once the native function running returns,
     * with eip and esp as if it had returned.
     */
    void yield() { _yield = true; }
    /**
     * Ends the current run with an error once the native function running
     * returns (a fatal error of the program's, say). Only the first message
     * is kept.
     */
    void abort(std::string message) {
        if (_abort.empty())
            _abort = std::move(message);
    }
    /**
     * Goes on, once the native function running returns, in the call()
     * whose part of the stack `stackAddress` is in: those made since, and
     * the natives that made them, are left where they are (their C++
     * objects destroyed). The registers and eip stay as the native leaves
     * them. For the ends of unwinding and longjmp, which go back to a
     * function further up the stack.
     */
    void leaveTo(uint32_t stackAddress);
    /** What an instruction did that a processor raises an exception for. */
    enum class FaultKind : uint8_t {
        kNone, // the emulator's own: stopped, a native's abort, a limit
        kMemory,
        kDivision,
        kDivisionOverflow,
        kInstruction, // undefined, or not implemented here
        kBreakpoint,
        kPrivileged,
        kBound, // BOUND's index outside its bounds
        kSimd,  // an SSE exception MXCSR doesn't mask (#XM)
        // INT n outside DOS, its vector in Fault::address; eip at the INT
        kInterrupt,
    };
    struct Fault {
        std::string message;
        FaultKind kind = FaultKind::kNone;
        uint32_t address = 0; // kMemory: what was accessed; kInterrupt: the vector
        bool write = false;   // kMemory
    };
    /**
     * Given each fault an instruction makes, with eip at that instruction,
     * before the run ends for it: true if it was seen to, and the run goes
     * on from the registers as they are then.
     */
    std::function<bool(Cpu &cpu, const Fault &fault)> onFault;
    // Called before each instruction, and before each native function is
    // entered (eip is then its address); for tracing.
    std::function<void(Cpu &cpu)> trace;
    /**
     * Observes the next EIP after each decoded block (or each stepped instruction), a native return,
     * or a host call. The second argument is the previous instruction's address, or zero for a host call.
     * The observer leaves cached decoding enabled and bypasses JIT dispatch.
     */
    std::function<void(Cpu &cpu, uint32_t from)> transferTrace;
    // What RDTSC reads; without it, the instructions run so far.
    std::function<uint64_t()> timeStamp;

    // Threads switched at any instruction.

    /**
     * Everything a thread of the program has of its own, for running
     * several on the one processor, each on a host thread of its own, one
     * at a time, the context swapped when they change over (Win32Process's
     * host threads). Natives that wait swap it themselves; the others
     * change over between two instructions, every `length` instructions:
     * `fn` is called there, and returning false ends the run with
     * stopMessage.
     */
    ///@{
    Context saveContext() const;
    void loadContext(const Context &c);
    void setSlice(uint32_t length, std::function<bool(Cpu &cpu)> fn) {
        _sliceLength = length;
        _nextSlice = _executed + length;
        _slice = std::move(fn);
    }
    ///@}
    std::string stopMessage = "the run was stopped";

    // The registers as they were when the last call() failed (before they
    // were put back), for reports.
    std::array<uint32_t, 8> faultReg{};
    uint32_t faultEip = 0;

    /**
     * Sets the stack: the emulated code's, which call() uses; set before
     * the first call (it grows down from `top`).
     */
    void setStack(uint32_t top) { reg[ESP] = top; }

    // DOS programs (docs/common/x86/cpu.md#dos-programs).

    /** The segment registers, in the instruction set's order: sreg's indexes. */
    enum SegmentRegister { kEs, kCs, kSs, kDs, kFs, kGs };
    /** The devices at the processor's I/O ports, which IN, OUT, INS and OUTS reach. */
    class PortBus {
    public:
        virtual ~PortBus() = default;
        /** What `port` gives, `size` bytes (1, 2 or 4) of it. */
        virtual uint32_t in(uint16_t port, int size) = 0;
        virtual void out(uint16_t port, uint32_t value, int size) = 0;
    };
    /** Where an interrupt goes that the host's handler leaves: a 32-bit gate (Intel SDM vol. 3, 6.11). */
    struct Gate {
        uint16_t selector = 0;
        uint32_t offset = 0;
        bool present = false;
        bool trap = false; // a trap gate's handler keeps IF; an interrupt gate's starts with it clear
    };
    /** What a DOS program's processor has that a Windows program's hasn't. */
    struct Dos {
        PortBus *ports = nullptr; // not owned; none: every port reads all ones, and writes go nowhere
        /**
         * Sees to an interrupt in C++ (INT n, INT3, INTO, INT1, or an external
         * one), with eip past the instruction: true if it did, false to go
         * through the vector's gate. It mustn't call back into the program.
         */
        std::function<bool(Cpu &cpu, uint8_t vector)> interrupt;
        /** The vector of the external interrupt the line asks for, as an 8259A answers INTA. */
        std::function<uint8_t(Cpu &cpu)> acknowledge;
        /**
         * The base of the segment `selector` names, for loading a segment
         * register: false if it names none, and the load faults. None: every
         * segment's base is 0.
         */
        std::function<bool(Cpu &cpu, uint16_t selector, uint32_t &base)> segmentBase;
        /**
         * What `selector` names, for LAR and LSL: its access rights as LAR
         * gives them (the descriptor's second doubleword masked with
         * 00F0FF00h) and its limit in bytes; false if it names none, and
         * they clear ZF. None: every selector names none.
         */
        std::function<bool(Cpu &cpu, uint16_t selector, uint32_t &rights, uint32_t &limit)> describe;
        bool firstPage = true; // the first page read and written as any other, not a fault
    };
    /**
     * Runs DOS programs from now on: interrupts, ports, CLI and STI, HLT and
     * segment bases as the processor has them, where a Windows program's
     * faults, does nothing or keeps the model flat. Can't be undone.
     */
    void setDos(Dos dos);
    bool dos() const { return _dos != nullptr; }
    /** Sets the gate of `vector` (setDos first). */
    void setGate(uint8_t vector, const Gate &gate);
    /**
     * Raises or lowers the external interrupt line, as a PIC does: while
     * it's raised and IF is set, the interrupt is taken between two
     * instructions (Dos::acknowledge gives its vector). On the processor's
     * thread, between runs or from a device the program reaches (setDos
     * first).
     */
    void setInterruptLine(bool raised);
    /**
     * Takes interrupt `vector` as INT n would, with eip where it returns to:
     * for a fault's handler (onFault) to give the program its exception.
     */
    void enterInterrupt(uint8_t vector);
    /** A segment register's selector and base, set as a load of it would (setDos first). */
    void setSegment(int s, uint16_t selector, uint32_t base);
    uint32_t segmentBase(int s) const { return s == kFs ? fsBase : _segmentBase[size_t(s)]; }
    /** Whether the interrupt being taken is the external one, for Dos::interrupt. */
    bool takingExternal() const { return _dos && _dos->external; }
    /** Whether HLT has stopped the processor until an interrupt is taken. */
    bool halted() const { return _dos && _dos->halted; }
    /** Why run() ended. */
    enum class RunEnd : uint8_t {
        kSlice,  // its instructions were run
        kHalted, // HLT, with no interrupt to take
        kYield,  // a native asked (yield())
    };
    /**
     * Runs from the current state, as resume() does, for `instructions` at
     * most, or until HLT halts it: for a host that runs its devices between
     * slices, and raises their interrupts.
     */
    Error run(uint64_t instructions, RunEnd &end);
    /**
     * Ends run() before the next instruction it would run, as a slice's
     * end does: for a device the program reaches, whose next event its
     * access brought nearer than the run's end. Outside run(), nothing.
     */
    /**
     * A DOS program's processor's state, saved or loaded between runs:
     * its registers, x87 unit, segments, gates and memory
     * (docs/common/state.md). A load drops the decoded blocks and the
     * Jit's code, made again as the program runs. Its natives and its DOS
     * hooks are its host's, made the same way before the load.
     */
    void sync(SavedState &s);
    /** An x87 unit's registers, saved or loaded. */
    static void sync(SavedState &s, Fpu &fpu);
    /** Drops every decoded block and the Jit's code, for memory changed all at once. */
    void forgetCode();
    void endRun() {
        if (_runEnd) {
            _runEnd = _executed ? _executed : 1;
            _stop.fetch_or(kAttention, std::memory_order_relaxed);
        }
    }

private:
    [[noreturn]] void fault(const std::string &message, FaultKind kind = FaultKind::kNone);
    [[noreturn]] void undefined(const std::string &message) { fault(message, FaultKind::kInstruction); }
    [[noreturn]] void memoryFault(uint32_t address, uint32_t size, bool write);
    // A load outside memory: 0 in the first page if readableFirstPage, else
    // a fault.
    uint32_t loadOutside(uint32_t address, int size);
    bool inDevice(uint32_t a, int size) const {
        return a < _deviceStart + _deviceBytes && uint64_t(a) + uint32_t(size) > _deviceStart;
    }
    uint32_t loadDevice(uint32_t a, int size);
    void storeDevice(uint32_t a, uint32_t v, int size);
    uint32_t _deviceStart = 0;
    uint32_t _deviceBytes = 0;
    std::function<uint8_t(uint32_t)> _deviceLoad;
    std::function<void(uint32_t, uint8_t)> _deviceStore;
    // A load in the first page from native code (the Jit's), to be run
    // again by the interpreter (readableFirstPage).
    struct FirstPageLoad {};
    // The count at which runs must stop for events(): the instruction
    // limit, or the next slice; and those, when it's reached (false: no
    // slice ran).
    uint64_t eventsAt() const {
        uint64_t at = _limit ? _limitAt : ~uint64_t(0);
        if (_sliceLength && _nextSlice - 1 < at)
            at = _nextSlice - 1;
        if (_runEnd && _runEnd < at)
            at = _runEnd;
        if (_sampleAt && _sampleAt - 1 < at)
            at = _sampleAt - 1;
        return at;
    }
    bool events();
    void pushSegment(int s);
    void popSegment(int s);
    // A load of segment register `s`: its selector only in the flat model,
    // its base too for DOS programs.
    void loadSegment(int s, uint16_t selector);
    void loadFarPointer(int segment, int osz);
    void farTransfer(uint16_t selector, uint32_t offset, bool call);
    void farReturn(uint32_t release);
    [[noreturn]] void undefinedOpcode(uint8_t op);

    // DOS programs' state: none for Windows programs.
    struct DosState {
        Dos dos;
        std::array<Gate, 256> gates{};
        bool line = false;
        bool halted = false;
        bool external = false; // while the external interrupt is entered
        // executed() just after an STI that set IF, or a load of SS: an
        // interrupt waits for the instruction after it (Intel SDM vol. 3,
        // 6.8.3, and STI's page).
        uint64_t heldAt = ~uint64_t(0);
    };
    std::unique_ptr<DosState> _dos;
    // The bases of ES, CS, SS and DS (FS's is fsBase, GS's here too); any of
    // the first four non-zero (_segmented), every instruction is interpreted,
    // the cache's blocks keeping a flat model.
    std::array<uint32_t, 6> _segmentBase{};
    bool _segmented = false;
    // CS a 16-bit code segment (its descriptor's D bit clear, SDM vol. 3,
    // 3.4.5): operands and addresses 16-bit unless a prefix says, one
    // instruction at a time. A DOS extender's programs have a little.
    bool _code16 = false;
    // run()'s end, in executed() (0: none), and whether it was reached.
    uint64_t _runEnd = 0;
    bool _runEnded = false;
    // The bits of _stop: a stop asked for (requestStop), or something to see
    // to between two instructions (attend): an interrupt, or a run to leave
    // the cache's blocks.
    static constexpr uint8_t kStopAsked = 1;
    static constexpr uint8_t kAttention = 2;
    void attend();
    // Takes the external interrupt if the line is raised and IF set.
    void takeInterrupt();
    // Asks for attend() if an interrupt may be taken now.
    void interruptWindow() {
        if (_dos->line && (eflags & IF))
            _stop.fetch_or(kAttention, std::memory_order_relaxed);
    }
    void halt();
    void iret();
    uint32_t portIn(uint16_t port, int size);
    void portOut(uint16_t port, uint32_t value, int size);
    void stringPort(uint8_t op); // INS, OUTS
    // push() and pop() at SS's base, for the interpreter.
    void pushStack(uint32_t v) {
        reg[ESP] -= 4;
        store(reg[ESP] + _segmentBase[kSs], v, 4);
    }
    uint32_t popStack() {
        const uint32_t v = load(reg[ESP] + _segmentBase[kSs], 4);
        reg[ESP] += 4;
        return v;
    }
    // By the operand size, 2 or 4 bytes.
    void pushSized(uint32_t v, int size) {
        reg[ESP] -= uint32_t(size);
        store(reg[ESP] + _segmentBase[kSs], v, size);
    }
    uint32_t popSized(int size) {
        const uint32_t v = load(reg[ESP] + _segmentBase[kSs], size);
        reg[ESP] += uint32_t(size);
        return v;
    }
    // An access outside valid(): a fault, but in a DOS program's first page.
    void outside(uint32_t a, uint32_t size, bool write);
    bool liveFirstPage(uint32_t a, uint32_t size) const {
        return _dos && _dos->dos.firstPage && uint64_t(a) + size <= _memory.size();
    }
    // One of those, after its opcode: to mmx(), sseInstruction() or amd3dNow().
    void simd(uint8_t op);
    void mmx(uint8_t op); // mmx.cpp: 0f 60-7f and 0f d0-ff
    // SSE's MMX-register instructions (mmx.cpp), with the profile's SSE.
    void mmxExtension(uint8_t op);
    // sse.cpp: 0f 10-18, 28-2f, 50-5f, ae, c2-c6, and those of 0f 60-7f
    // and d0-ff with a 66, f2 or f3 prefix, with the profile's SSE, SSE2 or
    // SSE3.
    void sseInstruction(uint8_t op);
    // SSE2's integer instructions on the XMM registers (mmx.cpp), from
    // sseInstruction; `form` is the prefix: 0x66, 0xf3 or 0xf2.
    void xmmInteger(uint8_t op, uint8_t form);
    // 3dnow.cpp: 3DNow!, 0f 0f with its suffix, and FEMMS (0f 0e) and the
    // prefetches (0f 0d), with the profile's 3DNow!.
    void amd3dNow(uint8_t op);
    // Whether the profile reports AMD's MMX extensions (0x80000001's EDX
    // bit 22), which are SSE's MMX-register instructions without SSE.
    bool runsAmdMmx() const;
    // Whether the profile reports SSE (and SSE2, SSE3) and the system keeps it.
    bool runsSse() const;
    bool runsSse2() const;
    bool runsSse3() const;
    // MXCSR's bits this processor has: DAZ with SSE2.
    uint32_t mxcsrMask() const;
    std::array<uint32_t, 4> loadXmm(uint32_t a);
    void storeXmm(uint32_t a, const std::array<uint32_t, 4> &v);
    // FXSAVE and FXRSTOR's 512 bytes at a, 16-aligned.
    void fxsave(uint32_t a);
    void fxrstor(uint32_t a);
    // st(i) as the 80 bits FSAVE and FXSAVE store, with an exact
    // integer's or an MMX value's whole mantissa (fpu.cpp); and loaded from them.
    static void extendedImage(const Fpu &fpu, int i, uint8_t *e);
    void loadExtendedImage(int i, const uint8_t *e);
    // A general protection fault, which Windows reports as an access
    // violation at 0xffffffff.
    [[noreturn]] void protectionFault(const std::string &message);
    uint64_t loadQword(uint32_t a) { return load(a, 4) | uint64_t(load(a + 4, 4)) << 32; }
    void storeQword(uint32_t a, uint64_t v) {
        at(a, 8, true);
        store(a, uint32_t(v), 4);
        store(a + 4, uint32_t(v >> 32), 4);
    }
    // Copies st(from)'s exact integer, if it has one, to st(to).
    void copyExact(int to, int from);
    // FXCH st(i)'s for the exact integers and MMX values: they move with
    // their registers.
    void exchangeExtras(int i);
    void step();
    void execute();
    void runUntil(uint32_t returnAddress);
    // runUntil, going on after a leaveTo() that ends here and a fault
    // onFault saw to.
    void runOn(uint32_t returnAddress);
    void runCached(uint32_t returnAddress, uint32_t nativeStart);
    void callNative(uint32_t address);

    // Memory as the instructions see it (faulting).
    uint8_t *at(uint32_t a, uint32_t size, bool write = false);
    // at(), for writing: notes a write to a page holding cached code.
    uint8_t *atWrite(uint32_t a, uint32_t size);
    uint32_t load(uint32_t a, int size);
    void store(uint32_t a, uint32_t v, int size);
    void push(uint32_t v);
    uint32_t pop();
    uint32_t fetch8();
    uint32_t fetch16();
    uint32_t fetch32();

    // The instruction being run: prefixes, and its ModRM operand.
    struct Decoded {
        bool opSize16 = false;
        bool rep = false;
        bool repne = false;
        uint32_t segment = 0;    // the memory operand's segment's base: a prefix's, or DS's
        bool overridden = false; // by a prefix
        bool hasModrm = false;
        uint8_t mod = 0;
        uint8_t regField = 0;
        uint8_t rm = 0;
        uint32_t address = 0; // of a memory operand
        bool memoryOperand = false;
        bool address16 = false; // in a 16-bit code segment without 67h, or a 32-bit one with it
    } _d;
    void decodeModrm();
    void decodeModrm16();
    uint32_t moffs();             // a moffs operand's address, with its segment
    uint32_t popReturn(int size); // a near return's address
    uint32_t readRm(int size);
    void writeRm(int size, uint32_t v);
    uint32_t readReg(int size, int r) const;
    void writeReg(int size, int r, uint32_t v);

    // Integer operations, setting the flags.
    uint32_t alu(int op, uint32_t a, uint32_t b, int size);
    uint32_t shift(int op, uint32_t v, uint32_t count, int size);
    void setLogicFlags(uint32_t result, int size);
    bool condition(int cc) const;
    void group3(int size);
    void stringOp(uint8_t op);
    void twoByte();
    void x87(uint8_t op);

    // x87 helpers.
    RELUVA_FORCE_INLINE double &st(int i) { return fpu.regs[size_t((fpu.top + i) & 7)]; }
    void fpuCompare(double a, double b, bool setEflags, bool unordered);
    double fpuRound(double v) const;

    Memory _memory;
    uint32_t _span = 0; // its size less the first page (valid)
    struct NativeEntry {
        std::string name;
        Native fn;
        bool writesTracked = false;
        uint64_t calls = 0;
    };
    std::vector<NativeEntry> _natives;
    std::vector<std::string> _nativesRefused;
    const uint32_t _maxNatives;
    uint32_t _nativeBase = 0; // natives are at _nativeBase + 16 * index
    static constexpr uint32_t kNativeStride = 16;
    // What addNative() gives once it's full: halfway into the slot below the
    // natives, whose start is call()'s return address.
    uint32_t noRoom() const { return _nativeBase - kNativeStride / 2; }
    uint32_t _instructionStart = 0;
    // For the native code's SIMD (jit.h's Kind::kSimd): the host's MXCSR
    // while the guest's modes are in it, a word to load MXCSR from, and
    // what SSE runs (0 none, 1 SSE, 2 SSE2 too), as runCached finds it.
    uint32_t _hostMxcsr = 0;
    uint32_t _mxcsrScratch = 0;
    uint8_t _simdLevel = 0;
    uint64_t _executed = 0;
    uint64_t _limit = 0;
    uint64_t _limitAt = 0;
    std::atomic<uint8_t> _stop{0}; // kStopAsked, kAttention
    // The decoded-instruction cache (cpu_cache.cpp): blocks of
    // instructions, direct-mapped by their first's address.
    friend struct CachedOps;
    struct Cached {
        using Handler = void (*)(Cpu &, const Cached &);
        Handler run = nullptr;
        // the memory operand's displacement; the immediate
        uint32_t disp = 0;
        uint32_t imm = 0;
        uint8_t length = 0; // its bytes' count (0: run from them each time)
        // ModRM's reg field, a register operand, the operation
        uint8_t reg = 0;
        uint8_t rm = 0;
        uint8_t sub = 0;
        // the memory operand's registers (-1: none)
        int8_t base = -1;
        int8_t index = -1;
        uint8_t scale = 0;
        // a memory operand; FS's base added
        bool mem : 1 = false;
        bool fs : 1 = false;
        bool ends : 1 = false; // it may go elsewhere (or runs from its bytes): its block's last
        bool simd : 1 = false; // CachedOps::simd's or one of its family's: `sub` and `imm` as it has them
    };
    // Instructions run one after another: those up to the first that may go
    // elsewhere. Valid while its bytes are still there (code, the first
    // `words` 8-byte words from start, the last masked to `bytes`).
    static constexpr int kBlockOps = 16;
    static constexpr int kBlockWords = 8;
    // What's read each time a block runs comes first, in as few cache lines
    // as can be (a profile on Visual Studio's build found the table's
    // misses a good part of the loop's time): the block's start, then its
    // instructions; the bytes to check them against, seldom read, last.
    struct alignas(64) Block {
        uint32_t start = 0xffffffffu;
        uint32_t epoch = 0; // _codeEpoch when its bytes were last checked
        uint8_t count = 0;
        uint8_t bytes = 0;
        uint8_t words = 0;
        // Where it's likely to go next (0xffffffff: not known): a jump's
        // or call's target, both ways of a conditional jump, or straight on.
        // Their blocks are fetched into the cache while this one runs.
        uint32_t next[2] = {0xffffffffu, 0xffffffffu};
        uint32_t jitGeneration = 0; // the Jit's when `jit` was made for it (0: none)
        const uint8_t *jit = nullptr;
        uint8_t runs = 0; // since made, before its code (made on the second)
        Cached ops[kBlockOps];
        uint64_t lastMask = 0;
        uint64_t code[kBlockWords]{};
    };
    static constexpr uint32_t kBlockEntries = 1u << 15;
    // A block's pair of slots (it's in either: a hot block another hot one
    // shares its slot with had them take each other's place millions of
    // times in a game's attract sequence), the first of them: the top bits
    // of its start times 2^32 / phi (Fibonacci hashing), the low one
    // cleared. The Jit's dispatch works it out the same way.
    static uint32_t slotOf(uint32_t eip) { return ((eip * 0x9e3779b1u) >> (32 - 15)) & ~1u; }
    // Which of each pair was used last (bit 0: the second), for the one to
    // replace.
    std::vector<uint8_t> _recent = std::vector<uint8_t>(kBlockEntries / 2);
    static_assert(kBlockEntries == 1u << 15, "slotOf's bits");
    static_assert(sizeof(Cached) == 24, "a cached instruction in 24 bytes");
    std::vector<Block> _blocks;
    std::unique_ptr<Jit> _jit; // made with the blocks, if it can be
    int _jitDepth = 0;         // native code running (natives call back in): none, before the Jit forgets it
    // runCached's bounds, for the Jit's dispatch: where the run returns,
    // where natives start, and the count's limit.
    struct {
        uint32_t returnAddress = 0;
        uint32_t nativeStart = 0;
        uint64_t end = 0;
    } _run;
    void compileBlock(Block &b);
    // Blocks with native code that others took the place of in the table,
    // by their start, to put back as they were (decoded and made) when
    // their address comes round again with the same bytes: the table is
    // direct-mapped, and making blocks again took a fifteenth of a game's
    // time. Forgotten all at once when there are too many.
    std::unordered_map<uint32_t, std::unique_ptr<Block>> _spare;
    static constexpr size_t kSpareBlocks = 1u << 15;
    // The block for `at`, from _spare if it's there and its bytes are the
    // same, else made (build).
    void rebuild(Block &b, uint32_t at);
    // The code epoch back to 1, no block's stamp left current and the Jit's
    // code gone (codeEpochRenewal); with no native code running.
    void renewCodeEpoch();
    static void jitMemoryFault(void *cpu, uint32_t address, uint32_t access); // for the Jit's code
    static int jitCallNative(void *cpu);
    void decode(Cached &e, uint32_t at);
    void build(Block &b, uint32_t at);
    // A block's bytes are checked again only when code may have changed
    // since: _codeEpoch moves on whenever an instruction writes to a page
    // holding a cached block (_codePages, marked as blocks are made) or a
    // native notes one (noteWrite), after any other native, and each time
    // runUntil starts, as the host may have written memory since.
    std::vector<uint8_t> _codePages;
    uint32_t _codeEpoch = 1;
    RELUVA_FORCE_INLINE void notePageWrite(uint32_t a) {
        if (_codePages[a >> 12]) [[unlikely]]
            ++_codeEpoch;
    }
    // The block running, counted whole before it ran: its instructions
    // (the table's, or the copy its native code has), how many, and where
    // it began. No block: ops nullptr.
    struct {
        const Cached *ops = nullptr;
        uint32_t count = 0;
        uint32_t start = 0;
    } _counting;
    void uncountBlock(); // takes back the count of its instructions not run
    // What counts() gives, kept while counting; the JIT's count is what's
    // left of executed()'s rise, its code counting blocks as it goes.
    struct Tally {
        uint64_t executedAt = 0; // _executed when counting began
        uint64_t stepped = 0;
        uint64_t looped = 0;
        uint64_t stopped = 0;
        bool inLoop = false; // a block in the loop, counted whole: uncountBlock takes back from looped
        // By prefixes and opcode (fromBytesKey): runs, and those ending their block.
        std::unordered_map<uint64_t, std::pair<uint64_t, uint64_t>> fromBytes;
        uint64_t blocksByJump = 0;
        uint64_t blocksByFromBytes = 0;
        uint64_t blocksFull = 0;
        uint64_t blocksCompiled = 0;
        std::vector<uint64_t> nativeCallsAt;                    // each native's calls when counting began
        std::unordered_map<uint32_t, uint64_t> samples;         // eip, by the times it was sampled
        std::unordered_map<uint32_t, uint64_t> replacedCallsAt; // each replacement's calls when counting began
    };
    std::unique_ptr<Tally> _tally;
    // A function run by a host's (replaceFunction), by its address.
    struct Replaced {
        std::string name;
        ReplacedFn fn = nullptr;
        uint32_t popBytes = 0;
        std::vector<uint8_t> bytes; // as they were replaced
        uint64_t checkedEpoch = 0;  // _codeEpoch when the bytes were compared last
        bool same = true;
        uint64_t calls = 0; // those fn did
    };
    std::unordered_map<uint32_t, Replaced> _replaced;
    // The replacement at eip run, if there's one whose bytes are the same
    // and it does this call: eip is then where it returns to.
    bool runReplaced();
    void countFromBytes(bool ends); // the instruction at eip, about to run from its bytes in a block
    int _depth = 0;
    std::string _abort;
    bool _yield = false;
    struct Yield {};
    // The call()s and resume()s running on this thread, the innermost
    // first: the depth of each, and the stack below which is its own.
    struct Run {
        uint32_t base;
        int depth;
        const Run *outer;
    };
    const Run *_runs = nullptr;
    // One more, until it ends, whether by returning or an exception.
    struct Entered {
        Cpu &cpu;
        Run run;
        Entered(Cpu &c, uint32_t base) : cpu(c), run{base, ++c._depth, c._runs} { c._runs = &run; }
        ~Entered() {
            --cpu._depth;
            cpu._runs = run.outer;
        }
        Entered(const Entered &) = delete;
        Entered &operator=(const Entered &) = delete;
    };
    int _leaveDepth = 0; // leaveTo's, until the native returns; 0: none
    struct Leave {
        int depth;
        std::array<uint32_t, 8> reg;
        uint32_t eip;
    };
    uint32_t _sliceLength = 0;
    uint64_t _nextSlice = 0; // when the next slice is due (in instructions run)
    uint64_t _sampleAt = 0;  // while counting, when eip is next sampled; 0, not counting
    std::function<bool(Cpu &cpu)> _slice;
};

// The hot paths of running instructions, inline.

RELUVA_FORCE_INLINE uint8_t *Cpu::at(uint32_t a, uint32_t size, bool write) {
    if (!valid(a, size)) [[unlikely]]
        outside(a, size, write);
    return _memory.data() + a;
}

RELUVA_FORCE_INLINE uint32_t Cpu::load(uint32_t a, int size) {
    if (!valid(a, uint32_t(size))) [[unlikely]]
        return loadOutside(a, size);
    if (inDevice(a, size)) [[unlikely]]
        return loadDevice(a, size);
    const uint8_t *p = _memory.data() + a;
    if (size == 1)
        return p[0];
    if (size == 2)
        return uint32_t(p[0] | p[1] << 8);
    uint32_t v;
    std::memcpy(&v, p, 4);
    return v;
}

inline uint8_t *Cpu::atWrite(uint32_t a, uint32_t size) {
    uint8_t *p = at(a, size, true);
    for (uint32_t page = a >> 12; page <= (a + size - 1) >> 12; ++page)
        if (_codePages[page])
            ++_codeEpoch;
    return p;
}

RELUVA_FORCE_INLINE void Cpu::store(uint32_t a, uint32_t v, int size) {
    if (inDevice(a, size)) [[unlikely]] {
        storeDevice(a, v, size);
        return;
    }
    uint8_t *p = at(a, uint32_t(size), true);
    notePageWrite(a); // a write reaching into the next page: that's marked too (build)
    if (a < watchEnd && a + uint32_t(size) > watchStart && onWatchedStore) [[unlikely]]
        onWatchedStore(*this, a, v, size);
    if (size == 1)
        p[0] = uint8_t(v);
    else if (size == 2) {
        p[0] = uint8_t(v);
        p[1] = uint8_t(v >> 8);
    } else
        std::memcpy(p, &v, 4);
}

RELUVA_FORCE_INLINE void Cpu::push(uint32_t v) {
    reg[ESP] -= 4;
    store(reg[ESP], v, 4);
}

RELUVA_FORCE_INLINE uint32_t Cpu::pop() {
    const uint32_t v = load(reg[ESP], 4);
    reg[ESP] += 4;
    return v;
}

// The x87 stack (fpu.cpp has the rest of the unit).
RELUVA_FORCE_INLINE void Cpu::fpuPush(double v) {
    fpu.top = uint8_t((fpu.top - 1) & 7);
    fpu.regs[fpu.top] = v;
    fpu.tags &= uint8_t(~(1u << fpu.top));
    fpu.exactValid &= uint8_t(~(1u << fpu.top));
}

RELUVA_FORCE_INLINE double Cpu::fpuPop() {
    const double v = fpu.regs[fpu.top];
    fpu.tags |= uint8_t(1u << fpu.top);
    fpu.top = uint8_t((fpu.top + 1) & 7);
    return v;
}

RELUVA_FORCE_INLINE double Cpu::fpuRound(double v) const {
    // Precision control 0: 24 bits (a game may set it for speed, or
    // Direct3D for it). It rounds only FADD, FSUB, FMUL, FDIV (and their
    // forms) and FSQRT; the transcendental instructions' results don't
    // follow it (Intel SDM vol. 1, 8.1.5.2).
    return (fpu.control & 0x300) == 0 ? double(float(v)) : v;
}

/**
 * `result` of an x87 operation on `x` and `y`: if it's a NaN that neither
 * was (an invalid operation's), the x87's, which is negative. The host's
 * depends on its processor (an ARM's is positive) and its library.
 */
inline double x87Result(double result, double x, double y = 0) {
    return std::isnan(result) && !std::isnan(x) && !std::isnan(y) ? -std::numeric_limits<double>::quiet_NaN() : result;
}

/** The same for +, -, *, / and the square root, which an x86 host works out as the x87 does. */
RELUVA_FORCE_INLINE double x87Sum(double result, [[maybe_unused]] double x, [[maybe_unused]] double y = 0) {
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
    return result;
#else
    return x87Result(result, x, y);
#endif
}

// eip is an offset into CS, whose base is 0 but for DOS programs.
inline uint32_t Cpu::fetch8() {
    return load(_segmentBase[kCs] + eip++, 1);
}
inline uint32_t Cpu::fetch16() {
    const uint32_t v = load(_segmentBase[kCs] + eip, 2);
    eip += 2;
    return v;
}
inline uint32_t Cpu::fetch32() {
    const uint32_t v = load(_segmentBase[kCs] + eip, 4);
    eip += 4;
    return v;
}

RELUVA_FORCE_INLINE uint32_t Cpu::readReg(int size, int r) const {
    if (size == 4)
        return reg[size_t(r)];
    if (size == 2)
        return reg[size_t(r)] & 0xffff;
    return r < 4 ? reg[size_t(r)] & 0xff : (reg[size_t(r - 4)] >> 8) & 0xff;
}

RELUVA_FORCE_INLINE void Cpu::writeReg(int size, int r, uint32_t v) {
    if (size == 4)
        reg[size_t(r)] = v;
    else if (size == 2)
        reg[size_t(r)] = (reg[size_t(r)] & 0xffff0000u) | (v & 0xffff);
    else if (r < 4)
        reg[size_t(r)] = (reg[size_t(r)] & 0xffffff00u) | (v & 0xff);
    else
        reg[size_t(r - 4)] = (reg[size_t(r - 4)] & 0xffff00ffu) | (v & 0xff) << 8;
}

inline void Cpu::decodeModrm() {
    if (_d.hasModrm) [[unlikely]] // decoded once, by the cache (CachedOps::simd)
        return;
    const uint32_t m = fetch8();
    _d.hasModrm = true;
    _d.mod = uint8_t(m >> 6);
    _d.regField = uint8_t((m >> 3) & 7);
    _d.rm = uint8_t(m & 7);
    _d.memoryOperand = _d.mod != 3;
    if (!_d.memoryOperand)
        return;
    if (_d.address16) [[unlikely]] {
        decodeModrm16();
        return;
    }
    uint32_t a = 0;
    uint32_t base = _d.rm; // the base register (8: none)
    if (_d.rm == 4) {
        const uint32_t sib = fetch8();
        const uint32_t scale = sib >> 6;
        const uint32_t index = (sib >> 3) & 7;
        base = sib & 7;
        if (index != 4)
            a += reg[index] << scale;
        if (base == 5 && _d.mod == 0) {
            a += fetch32();
            base = 8;
        } else {
            a += reg[base];
        }
    } else if (_d.rm == 5 && _d.mod == 0) {
        a = fetch32();
        base = 8;
    } else {
        a = reg[_d.rm];
    }
    if (_d.mod == 1)
        a += uint32_t(int32_t(int8_t(fetch8())));
    else if (_d.mod == 2)
        a += fetch32();
    // Through ESP or EBP it's SS's, unless a prefix says (Intel SDM vol. 1, 3.7.4).
    if (_segmented && !_d.overridden && (base == ESP || base == EBP)) [[unlikely]]
        _d.segment = _segmentBase[kSs];
    _d.address = a + _d.segment;
}

inline uint32_t Cpu::readRm(int size) {
    return _d.memoryOperand ? load(_d.address, size) : readReg(size, _d.rm);
}

inline void Cpu::writeRm(int size, uint32_t v) {
    if (_d.memoryOperand)
        store(_d.address, v, size);
    else
        writeReg(size, _d.rm, v);
}

} // namespace reluva::x86
