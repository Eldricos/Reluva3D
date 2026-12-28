// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/x86/cpu16.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace reluva::dos {

class Kernel;
class Xms;

/**
 * A DPMI 0.9 host for 16-bit programs on the real-mode machine
 * (docs/common/dos/dpmi16.md), as a 16-bit DOS extender (Borland's RTM,
 * Rational's DOS/16M) looks for one through 2Fh's 1687h: the processor
 * switched to protected mode at its entry, interrupt 31h's services, and
 * each interrupt the program hasn't hooked in protected mode run by real
 * mode's handler, DOS's and the BIOS's among them. Real mode's hardware
 * interrupts go up to the program's protected-mode handlers. On the
 * processor's thread only.
 */
class Dpmi16 {
public:
    /** On `cpu`, with DOS's memory from `kernel` and memory past 1 MB from `xms`'s blocks, if there's an XMS driver. */
    Dpmi16(x86::Cpu16 &cpu, Kernel &kernel, Xms *xms);
    Dpmi16(const Dpmi16 &) = delete;
    Dpmi16 &operator=(const Dpmi16 &) = delete;

    /**
     * Puts its natives on the processor and its 1687h behind 2Fh's
     * vector, chaining to the handler there. In real mode, after the
     * kernel's start and the memory drivers'.
     */
    void start();
    /** Whether a program is a client, in protected mode or below it in real mode. */
    bool active() const { return _client.has_value(); }
    /** Ends the client whose PSP this is, as its program ends: what it allocated freed. */
    void end(uint16_t psp);
    /** Called with interrupt 31h's AX when it isn't supported: the program gets CF and 8001h. */
    std::function<void(uint16_t ax)> onUnsupported;

    /** The paragraphs 1687h asks the program for (SI): real mode's stack and protected mode's, 4K each. */
    static constexpr uint16_t kPrivateParagraphs = 0x200;

    /** Its state, saved or loaded: the client, the modes' frames, vectors and callbacks; its natives are made the same way before. */
    void sync(SavedState &s);

private:
    // The processor's whole state, either mode's.
    struct State {
        std::array<uint32_t, 8> reg{};
        uint32_t flags = 0;
        std::array<uint16_t, 6> seg{};
        uint32_t ip = 0;
    };
    // A switch of mode under way, kept till its return reaches the host.
    enum class Kind : uint8_t {
        kReflect,         // a software interrupt run in real mode: its registers back
        kReflectHardware, // a hardware one: the program's registers as they were
        kStructure,       // 0300h-0302h: real mode's registers back in the structure
        kCallback,        // real mode in a callback's procedure: back as its structure says
        kUp,              // a real-mode interrupt in a protected-mode handler: back as it was
    };
    struct Frame {
        Kind kind = Kind::kReflect;
        State saved;            // where the mode left goes on
        uint32_t structure = 0; // linear
        uint16_t realSp = 0;    // the host's real-mode stack in use below here; 0 none
        uint16_t pmSp = 0;      // and its protected-mode stack
    };
    struct Vector {
        uint16_t selector = 0;
        uint16_t offset = 0;
    };
    struct Callback {
        bool used = false;
        Vector procedure;
        Vector structure;
    };
    struct Client {
        uint16_t psp = 0;
        uint16_t hostSegment = 0; // the paragraphs 1687h asked for
        uint16_t pmStack = 0;     // a selector for protected mode's half of them
        uint16_t realStack = 0;   // DS for a callback's procedure: real mode's SS
        std::set<uint16_t> selectors;
        std::map<uint16_t, uint16_t> realSegments; // 0002h's, by segment
        std::map<uint16_t, uint16_t> codeSegments; // the entry's CS, by segment
        std::set<uint16_t> linear;                 // XMS's handles
        std::map<uint16_t, uint16_t> dosBlocks;    // 0100h's selectors' segments, by first selector
    };

    State save() const;
    void restore(const State &s);
    bool interrupt(uint8_t vector);
    bool fromReal(uint8_t vector);
    bool exception(uint8_t vector);
    void gate(Vector to);
    void reflect(uint8_t vector, const State &pm, bool results);
    void down(Kind kind, const State &pm, const State &rm, uint16_t cs, uint16_t ip, bool interruptFrame,
              uint16_t words, uint32_t structure, uint16_t ss, uint16_t sp);
    void downReturned();
    void up(Kind kind, const State &rm, Vector to, uint32_t structure);
    void upReturned();
    void enter();
    void callback(int index);
    void defaultHandler(uint8_t vector);
    void function();
    bool descriptors(uint16_t ax);
    bool dosMemory(uint16_t ax);
    bool vectors(uint16_t ax);
    bool realCalls(uint16_t ax);
    bool memory(uint16_t ax);
    void fail(uint16_t code);
    uint16_t realOf(uint16_t selector) const;
    uint16_t dataSelector(uint16_t segment);
    uint16_t newSelector(const x86::Cpu16::Descriptor &d, uint32_t count = 1);
    bool clientSelector(uint16_t selector) const;
    uint32_t linearOf(uint16_t selector, uint16_t offset) const;
    std::pair<uint16_t, uint16_t> realStack() const;
    uint16_t pmStackTop() const;
    bool hooked(uint8_t vector) const;
    void writeRealStructure(uint32_t at, const State &rm);
    State readRealStructure(uint32_t at) const;

    x86::Cpu16 &_cpu;
    Kernel &_kernel;
    Xms *_xms;
    std::optional<Client> _client;
    std::vector<Frame> _frames;
    std::array<Vector, 256> _vectors{};   // protected mode's; the host's default handlers at first
    std::array<Vector, 32> _exceptions{}; // 0203h's; selector 0, none
    std::array<Callback, 16> _callbacks{};
    std::array<uint16_t, 256> _defaults{};  // the default handlers' offsets
    std::array<uint16_t, 16> _callbackAt{}; // the callbacks' offsets, real mode's natives
    uint16_t _entry = 0;                    // 1687h's ES:DI
    uint16_t _downReturn = 0;
    uint16_t _upReturn = 0;
    uint16_t _exceptionReturn = 0;
    uint16_t _rawToProtected = 0;
    uint16_t _rawToReal = 0;
    uint16_t _saveState = 0;
    uint32_t _chained = 0; // 2Fh's handler before this host's
    bool _virtualIf = true;
};

} // namespace reluva::dos
