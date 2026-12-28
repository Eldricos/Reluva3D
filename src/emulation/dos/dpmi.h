// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/dos/bios.h"
#include "emulation/dos/interrupt21.h"
#include "emulation/x86/cpu.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace reluva::dos {

/**
 * A DPMI 0.9 host for a 32-bit program, as a DOS extender is one
 * (docs/common/dos/dpmi.md): interrupt 31h's descriptors, DOS and
 * linear memory, interrupt and exception vectors, real-mode interrupts
 * passed to DOS and the BIOS, and virtual interrupts; the program's
 * hardware interrupts and exceptions taken on a stack of the host's,
 * and every interrupt the program hasn't hooked seen to by DOS and the
 * BIOS in C++.
 *
 * It's the processor's interrupt hook, segment bases and fault handler
 * (hooks(), exception()), and keeps a little code of its own in memory,
 * the vectors' default handlers, which a program chains to.
 */
class Dpmi {
public:
    struct Settings {
        uint32_t conventionalStart = 0x10000; // DOS's memory for 0100h, linear, to 640K
        uint32_t conventionalEnd = 0xa0000;
        uint32_t extendedStart = 0x110000; // 0501h's, to extendedEnd
        uint32_t extendedEnd = 0;          // 0 for the end of memory; a VESA card's memory past it
        uint32_t hostCode = 0xf0000;       // the host's handlers, where the BIOS's ROM is
        uint32_t hostStackTop = 0xf0000;   // the host's stack, down from here
        uint32_t hostStackSize = 0x10000;
        uint8_t hostCall = 0xfe; // the vector the host's handlers call it by
        uint8_t processor = 4;   // 0400h's CL: an 80486
    };
    /** The selectors the host gives the program: flat, base 0 and limit 4 GB. */
    static constexpr uint16_t kCode = 0x0f;
    static constexpr uint16_t kData = 0x17;
    static constexpr uint16_t kHostStack = 0x1f;

    Dpmi(Interrupt21 &dos, Bios &bios, const Settings &settings);
    Dpmi(const Dpmi &) = delete;
    Dpmi &operator=(const Dpmi &) = delete;

    /** `dos` with this host's interrupt hook and segment bases, for Cpu::setDos (or the board's attach). */
    x86::Cpu::Dos hooks(x86::Cpu::Dos dos);
    /**
     * Puts the host's handlers and the real-mode vectors in memory, sets
     * every vector's gate to its default handler and the processor's
     * segment registers to the flat selectors.
     */
    void start(x86::Cpu &cpu);
    /** For Cpu::Dos::interrupt. */
    bool interrupt(x86::Cpu &cpu, uint8_t vector);
    /**
     * For Cpu::onFault: the program's exception, to its handler if it set
     * one (0203h), on the host's stack; false to end the run, as a host
     * ends a program for an exception it has no handler for.
     */
    bool exception(x86::Cpu &cpu, const x86::Cpu::Fault &fault);
    /** The exception a fault is, as the processor would raise it; none for the emulator's own. */
    static std::optional<uint8_t> exceptionNumber(const x86::Cpu::Fault &fault);

    /** A descriptor: base, limit in bytes less one, and 0009h's access bytes. */
    struct Descriptor {
        bool used = false;
        uint32_t base = 0;
        uint32_t limit = 0;
        uint8_t access = 0xf2;  // present, DPL 3, data, writable
        uint8_t extended = 0x4; // 32-bit (0009h's CH, its high nibble)
    };
    /**
     * A new descriptor, for the machine's own segments (the PSP's, the
     * environment's, a DJGPP stub's): data, or code with `access` FAh; 0
     * if there's no room.
     */
    uint16_t allocate(uint32_t base, uint32_t limit, uint8_t access = 0xf2, bool bits16 = false);
    /** A selector's descriptor, or none. */
    const Descriptor *descriptor(uint16_t selector) const;
    /** The exception that ended the run, when a handler gave it back to the host's default (0202h's). */
    std::optional<uint8_t> terminatedBy() const { return _terminatedBy; }
    /** Where the program was when an exception reached the host's default: its frame's. */
    struct Frame {
        uint8_t number = 0;
        uint32_t eip = 0;
        uint16_t cs = 0;
        uint32_t eflags = 0;
        uint32_t esp = 0;
        uint16_t ss = 0;
    };
    /**
     * Asked when an exception reaches the host's default (0202h's): true
     * if the machine saw to it (a child program ended, its parent going
     * on); false, or none, and the run ends (`terminatedBy()`).
     */
    std::function<bool(x86::Cpu &cpu, const Frame &frame)> onTerminate;

    /**
     * A client's own part of the host, as a child program starts: its
     * vectors, exception handlers, and what it has allocated.
     */
    struct Client {
        std::array<std::pair<uint16_t, uint32_t>, 256> vectors{};
        std::array<std::pair<uint16_t, uint32_t>, 32> exceptions{};
        std::set<uint32_t> linear;
        std::set<uint32_t> conventional;
        std::vector<bool> descriptors;
        std::array<bool, 16> callbacks{};
    };
    Client client() const;
    /** A client as it was, saved or loaded: a parent's, waiting for its child. */
    static void sync(SavedState &s, Client &c);
    /**
     * Ends the client started after `was`, as a host does at its end: what
     * it allocated freed, and the vectors and handlers put back.
     */
    void endClient(x86::Cpu &cpu, const Client &was);
    /** Linear memory of the host's, page-aligned, for the machine to load a program in: 0 if there's no room. */
    uint32_t allocateMemory(uint32_t size) { return allocateLinear(size); }
    /** DOS memory of `paragraphs`, as 0100h gives it but with no selector: its linear address, or 0. */
    uint32_t allocateDos(uint32_t paragraphs);
    /** Called with interrupt 31h's AX when it isn't supported: the program gets CF and 8001h. */
    std::function<void(uint16_t ax)> onUnsupported;
    /**
     * Resident programs' services (MSCDEX's, a mouse driver's), asked
     * first for an interrupt the program hasn't hooked, from protected mode
     * and from 0300h (`real`): true if one saw to it.
     */
    std::function<bool(x86::Cpu &cpu, uint8_t vector, bool real)> resident;
    /**
     * A resident program's far procedure in real mode (IPX's entry point),
     * which 0301h calls with the real-mode registers in place: true if
     * `segment`:`offset` is one and it was seen to. No other real-mode
     * code runs, so 0301h fails for any other.
     */
    std::function<bool(x86::Cpu &cpu, uint16_t segment, uint16_t offset)> realProcedure;
    /**
     * Calls the program's far procedure at `selector`:`offset` between two
     * of its instructions, as a hardware interrupt's handler is called: on
     * the host's stack, IF clear, a far return to the host, which puts
     * every register back as it was. The caller then sets the registers
     * the procedure takes. False, calling nothing, when it can't be now:
     * IF clear, an interrupt's handler running, the processor halted, or
     * one such call not yet returned.
     */
    bool call(x86::Cpu &cpu, uint16_t selector, uint32_t offset);

    /** Real mode's registers for callReal: the rest are 0. */
    struct RealRegisters {
        std::array<uint32_t, 8> reg{}; ///< By x86::Cpu's numbers: EAX, ECX, EDX, EBX, ESP (unused), EBP, ESI, EDI.
        uint16_t ds = 0;
        uint16_t es = 0;
    };
    enum class RealCall {
        kCalled,      ///< The callback's procedure is called; the program goes on after it.
        kBusy,        ///< Not now, as call() can't: try again later.
        kNotCallback, ///< Real-mode code, which doesn't run.
    };
    /**
     * A far call in real mode to `segment`:`offset`, as a resident driver
     * makes one to a handler a program gave it (the mouse's, an ECB's
     * ESR): if it's a real-mode callback (0303h), its procedure is called
     * between two of the program's instructions with `registers` in its
     * structure, and real mode's far return on the host's real-mode stack.
     */
    RealCall callReal(x86::Cpu &cpu, uint16_t segment, uint16_t offset, const RealRegisters &registers);
    /** Whether `segment`:`offset` is a real-mode callback's address. */
    bool isCallback(uint16_t segment, uint16_t offset) const { return callbackAt(segment, offset).has_value(); }
    /**
     * Called with the real-mode address a callback's procedure leaves in
     * its structure, when it's neither the host's return nor a callback
     * nor a vector's handler: real-mode code there doesn't run, and the
     * call ends as if it had returned.
     */
    std::function<void(uint16_t segment, uint16_t offset)> onRealCode;

    /** Its state, saved or loaded; a load fails if it was saved with a callback's procedure running, which save() won't do (canSave()). */
    void sync(SavedState &s);
    /** Whether it can be saved now: no callback's procedure running, whose end is C++'s. */
    bool canSave() const { return _through.empty(); }

private:
    struct Vector {
        uint16_t selector = 0;
        uint32_t offset = 0;
    };
    // A hardware interrupt taken on the host's stack: where the program was.
    struct Interrupted {
        uint16_t ss = 0;
        uint32_t esp = 0;
        uint16_t cs = 0;
        uint32_t eip = 0;
        uint32_t frame = 0; // the host stack's ESP below its frame, while the handler runs
    };

    bool serve(x86::Cpu &cpu, uint8_t vector);
    bool hostEntry(x86::Cpu &cpu);
    void deliver(x86::Cpu &cpu, uint8_t vector);
    void function(x86::Cpu &cpu);
    bool descriptors(x86::Cpu &cpu, uint16_t ax);
    bool memory(x86::Cpu &cpu, uint16_t ax);
    bool vectors(x86::Cpu &cpu, uint16_t ax);
    void realInterrupt(x86::Cpu &cpu);
    bool realProcedureCall(x86::Cpu &cpu, bool interruptFrame);
    bool realService(x86::Cpu &cpu, uint8_t vector);
    bool withRealRegisters(x86::Cpu &cpu, uint32_t at, const std::function<bool()> &body);
    void setVector(x86::Cpu &cpu, uint8_t vector, Vector v);
    bool hooked(uint8_t vector) const;
    // Onto the host's stack: below where it is, if on it; else below every
    // frame still in use there.
    void toHostStack(x86::Cpu &cpu) const;
    void push(x86::Cpu &cpu, uint32_t v);
    uint32_t base(uint16_t selector) const;
    void load(x86::Cpu &cpu, int segment, uint16_t selector);
    void refresh(x86::Cpu &cpu, uint16_t selector);
    uint32_t stub(uint8_t vector) const { return _settings.hostCode + uint32_t(vector) * kStubSize; }
    uint32_t allocateLinear(uint32_t size);
    uint16_t freeSelector(uint32_t count) const;

    static constexpr uint32_t kStubSize = 8;
    static constexpr uint32_t kExceptionReturn = 256; // the stubs after the vectors'
    static constexpr uint32_t kInterruptReturn = 257;
    static constexpr uint32_t kTerminate = 258;
    static constexpr uint32_t kCallReturn = 259;
    static constexpr uint32_t kCallbackReturn = 260; // after a callback's procedure's IRETD
    static constexpr uint32_t kStubs = 261;
    // A call()'s program, as it was: its registers, flags and segments.
    struct Called {
        std::array<uint32_t, 8> reg{};
        std::array<uint16_t, 6> sreg{};
        uint32_t eip = 0;
        uint32_t eflags = 0;
        uint32_t frame = 0; // as Interrupted's
    };
    std::optional<Called> _called;

    // A callback's procedure, and where it finds real mode's registers (0303h's DS:ESI, ES:EDI).
    struct Callback {
        bool used = false;
        Vector procedure;
        Vector structure;
    };
    // A real-mode call through callbacks, under way: the program as it was,
    // the real-mode stack below which a call inside it goes, and what
    // to do with the registers real mode ends with.
    struct Through {
        Called was;
        uint16_t stackSegment = 0;
        uint16_t stackBottom = 0;
        uint32_t frame = 0;
        uint32_t structure = 0; // linear
        std::function<void(x86::Cpu &cpu, uint32_t structure)> done;
    };
    std::optional<int> callbackAt(uint16_t segment, uint16_t offset) const;
    uint16_t realSegment() const { return uint16_t(_settings.hostCode >> 4); }
    uint32_t structureOf(int callback) const;
    // The real-mode stack for a call that brings none: the host's, below
    // any call still under way.
    std::pair<uint16_t, uint16_t> hostRealStack() const;
    void realPush(x86::Cpu &cpu, uint16_t segment, uint16_t &sp, uint16_t v);
    Called saved(const x86::Cpu &cpu) const;
    void restore(x86::Cpu &cpu, const Called &was);
    // Calls callback `callback`'s procedure, its structure already filled,
    // and `done` with it once real mode returns to the host.
    void through(x86::Cpu &cpu, int callback, const Called &was,
                 std::function<void(x86::Cpu &cpu, uint32_t structure)> done);
    bool callbackReturned(x86::Cpu &cpu);
    bool callbacks(x86::Cpu &cpu, uint16_t ax);
    // 0300h, 0301h and 0302h with the structure at `at`, when real mode's
    // address is a callback: false if it isn't.
    bool realToCallback(x86::Cpu &cpu, uint32_t at, uint16_t segment, uint16_t offset, bool interruptFrame,
                        uint16_t words);
    bool reflect(x86::Cpu &cpu, uint8_t vector, bool fromStub);
    std::array<Callback, 16> _callbacks{};
    std::vector<Through> _through;
    uint16_t _realStackSelector = 0; // DS for a callback's procedure: real mode's SS, made when first needed

    Interrupt21 &_dos;
    Bios &_bios;
    Settings _settings;
    std::vector<Descriptor> _ldt;
    std::map<uint16_t, uint16_t> _realSegments; // 0002h's selectors, by segment
    std::map<uint32_t, uint32_t> _conventional; // 0100h's blocks: paragraphs, by segment
    std::map<uint32_t, uint32_t> _linear;       // 0501h's blocks: size, by address (the handle)
    std::array<Vector, 256> _vectors{};         // protected mode's
    std::array<Vector, 32> _exceptions{};       // 0203h's; selector 0, the host's
    std::vector<Interrupted> _interrupted;      // hardware interrupts on the host's stack, innermost last
    std::optional<uint8_t> _terminatedBy;
    uint32_t _memoryEnd = 0;   // linear memory's end, from start()
    uint32_t _physicalEnd = 0; // the processor's memory, for 0800h
};

} // namespace reluva::dos
