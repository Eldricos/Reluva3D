// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "common/types.h"
#include "emulation/dos/files.h"
#include "emulation/dos/interrupt21.h"
#include "emulation/dos/real_program.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace reluva::x86 {
class Cpu16;
}

namespace reluva::dos {

/**
 * DOS for real-mode programs on the 16-bit processor
 * (docs/common/dos/real-mode.md): it loads MZ and COM programs with their
 * PSP and environment, keeps memory in DOS's chain of memory control
 * blocks, runs children (4B00h) and overlays (4B03h), ends programs and
 * keeps them resident, and keeps the vector table. The rest of interrupt
 * 21h is Interrupt21's, shared with the 32-bit machine.
 *
 * Its interrupts are native handlers in the vector table, so a program's
 * own can chain to them. On the processor's thread only.
 */
class Kernel {
public:
    struct Settings {
        /** DOS's own paragraph, for the code a program's run ends in. */
        uint16_t dataSegment = 0x0080;
        /** The first memory control block's segment. */
        uint16_t firstBlock = 0x0100;
        /** Conventional memory's end, a segment: 640K's. */
        uint16_t memoryTop = 0xa000;
    };

    Kernel(Interrupt21 &dos, Files &files, const Settings &settings);
    Kernel(const Kernel &) = delete;
    Kernel &operator=(const Kernel &) = delete;

    /**
     * Puts DOS in `cpu`'s memory, in real mode (setRealMode first): its
     * handlers for interrupts 20h to 24h, 27h, 28h and 2Fh, and memory free
     * from firstBlock to memoryTop.
     */
    void start(x86::Cpu16 &cpu);
    /**
     * Loads `program` (DOS's path) as the first program: its environment
     * with `environment`'s strings and its own path, its PSP with `tail`
     * (without its count and CR), the processor at its start.
     */
    Error load(x86::Cpu16 &cpu, const std::string &program, const std::string &tail,
               const std::vector<std::string> &environment);
    /** What the first program ended with (4Ch's AL, 0 for 00h and 20h), once it has: the run yields then. */
    std::optional<uint8_t> exitCode() const { return _exitCode; }
    /** Whether it ended resident (31h, 27h). */
    bool resident() const { return _resident; }
    /** The program running now's PSP. */
    uint16_t psp() const { return _psp; }
    /** Called with a program's PSP as it ends, before its parent goes on: for a DPMI host to end its client. */
    std::function<void(uint16_t psp)> onEnd;

    /** A block of `paragraphs` (48h): its segment, or 0 and the largest there is. */
    uint16_t allocate(x86::Cpu16 &cpu, uint16_t paragraphs, uint16_t owner, uint16_t &largest) const;
    /** Frees the block at `segment` (49h): 0, or DOS's error. */
    int release(x86::Cpu16 &cpu, uint16_t segment);
    /** Makes it `paragraphs` long (4Ah): 0, or DOS's error and the most it can be. */
    int resize(x86::Cpu16 &cpu, uint16_t segment, uint16_t paragraphs, uint16_t &most);

    /** Its state, saved or loaded: the process running and the parents waiting. */
    void sync(SavedState &s);

private:
    struct Child {
        uint16_t psp = 0;
        std::vector<int> handles; // open when it started: the others are its, closed at its end
        Interrupt21::Address dta;
    };
    struct Loaded {
        uint16_t psp = 0;
        uint16_t cs = 0;
        uint16_t ip = 0;
        uint16_t ss = 0;
        uint16_t sp = 0;
    };

    void function(x86::Cpu16 &cpu);
    void fail(x86::Cpu16 &cpu, int error);
    // Reads a program's file: false, and DOS's error, if it can't be.
    int readProgram(const std::string &path, RealProgram &program) const;
    // Its environment, PSP and image, as 4B00h makes them; DOS's error if not.
    int makeProcess(x86::Cpu16 &cpu, const std::string &path, const RealProgram &program,
                    const std::vector<std::string> &environment, const std::string &tail, uint16_t parent,
                    uint32_t terminate, Loaded &loaded);
    void exec(x86::Cpu16 &cpu);
    void overlay(x86::Cpu16 &cpu);
    // Ends the program running now: its parent goes on, or the run is over.
    void terminate(x86::Cpu16 &cpu, uint8_t code, bool keep, uint16_t keepParagraphs);
    // The environment's strings at `segment`, to the empty one.
    std::vector<std::string> environmentAt(const x86::Cpu16 &cpu, uint16_t segment) const;

    Interrupt21 &_dos;
    Files &_files;
    Settings _settings;
    uint16_t _psp = 0;
    uint16_t _strategy = 0; // 58h's: kept, though every allocation is the first fit
    std::vector<Child> _children;
    std::optional<uint8_t> _exitCode;
    bool _resident = false;
};

} // namespace reluva::dos
