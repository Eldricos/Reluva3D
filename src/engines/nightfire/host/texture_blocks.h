// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>

namespace reluva::nightfire {

/**
 * What RenderD3D.dll's alpha fit reads: a block's 16 alphas, its steps (6
 * or 8) and the renderer's tables and constants for them, as they are in
 * its memory (docs/engines/nightfire/research/texture-blocks.md).
 */
struct AlphaFitInput {
    std::array<float, 16> alphas{};
    uint32_t steps = 8;
    std::array<float, 8> fromLow{}; // each step's weight of the low end
    std::array<float, 8> toHigh{};  // and of the high end
    // Its constants: 0 and 1; 2^32, added to a step count read as
    // negative; the narrowest span it fits; a half; what both ends' sums
    // of weight times error are to be under, squared, for it to stop.
    float zero = 0;
    float one = 1;
    float wrap = 0;
    float narrowest = 0;
    float half = 0;
    float settled = 0;
};

/** The alpha fit's ends, and what it leaves that its caller could see. */
struct AlphaFitOutput {
    float low = 0;
    float high = 0;
    bool lastPointFitted = false; // the 16th alpha was fitted, in the last pass (ECX is left as it says)
    uint64_t instructions = 0;    // that the routine runs, its first included
};

/**
 * The alpha fit as the routine works it out in the emulator, on `fpu` (the
 * x87 unit's registers, stack and status as the routine leaves them).
 * @return false if it takes steps other than 6 or 8, which only the
 *         routine does.
 */
bool fitAlpha(const AlphaFitInput &in, x86::Cpu::Fpu &fpu, AlphaFitOutput &out);

/** What the colour fit reads: 16 RGB colours, its colours (3 or 4), tables and constants. */
struct ColourFitInput {
    std::array<std::array<float, 3>, 16> colours{};
    uint32_t steps = 4;
    std::array<float, 4> fromLow{};
    std::array<float, 4> toHigh{};
    std::array<float, 3> lowStart{}; // where the low end starts, from the renderer's writable data
    // Its constants: 0; 2^32 as above; the least squared size of the box,
    // and of the line, it fits; what all six sums of weight times error
    // are to be under, squared, for it to stop; a half; an eighth; -1.
    float zero = 0;
    float wrap = 0;
    float tiny = 0;
    float flat = 0;
    float settled = 0;
    float half = 0;
    float eighth = 0;
    float minusOne = 0;
};

/** The colour fit's ends, and where it left the registers. */
struct ColourFitOutput {
    std::array<float, 3> low{};
    std::array<float, 3> high{};
    /** Where it ended: all one colour, too short a line, the ends come too near, or fitted. */
    enum class End : uint8_t { kFlat, kLine, kNarrowed, kFitted };
    End end = End::kFitted;
    uint32_t lastStep = 0; // kFitted: the step the 16th colour was given (EDX is left as it says)
    uint64_t instructions = 0;
};

/**
 * The colour fit, as fitAlpha.
 * @return false if it takes other than 3 or 4 colours, or a colour falls
 *         outside the steps (as the routine, reading past its table, has it).
 */
bool fitColour(const ColourFitInput &in, x86::Cpu::Fpu &fpu, ColourFitOutput &out);

/**
 * RenderD3D.dll's two routines that fit a 4×4 block's alphas and colours
 * to DXT's ends, as it compresses the textures it loads, run natively
 * where their code is as expected (matched by a hash of its bytes): the
 * same results, bit for bit, and the same instructions counted, so the
 * instruction clock runs as it did. Where the native fit can't stand in
 * (other steps, a slice or the limit due among its instructions), the
 * routine runs, from a copy. Compare mode runs the copy every time and
 * checks it against what the native fit worked out.
 */
class TextureBlocks {
public:
    /** The stand-ins, the routines, or the routines checked against the stand-ins. */
    enum class Mode : uint8_t { kNative, kEmulated, kCompare };
    /** What the stand-ins did, and in compare mode what they were found to do. */
    struct Counts {
        uint64_t native = 0;    // calls the native fits stood in for
        uint64_t emulated = 0;  // calls the copies ran
        uint64_t compared = 0;  // of those, checked against the native fit
        uint64_t uncounted = 0; // of those, with a slice among them: another thread's instructions may be counted
        uint64_t differed = 0;  // of those, with a difference
        std::string difference; // the first, said
        std::map<std::string, uint64_t> differences; // the calls with each kind
    };
    /**
     * Puts the native fits over the routines of `render` as loaded
     * (kEmulated: nothing).
     * @param exactSlices Whether a thread's slice due among a routine's
     *        instructions has to come where it would (on the instruction
     *        clock): the routine runs then. Otherwise it comes after them.
     * @return false, changing nothing, if its code isn't the expected, or
     *         its image has no room for the copies past its sections.
     */
    bool install(x86::Cpu &cpu, const x86::Win32Process::Module &render, Mode mode, bool exactSlices);
    /** So far. */
    const Counts &counts() const { return _counts; }

private:
    struct Predicted {
        x86::Cpu::Fpu fpu;
        uint32_t eax = 0;
        uint32_t ecx = 0;
        uint32_t edx = 0;
        std::array<uint32_t, 6> results{}; // the floats' bits, at the output pointers
        uint32_t words = 0;                // of results
        std::optional<uint32_t> saved;     // the control word's copy, and the argument it goes over
        uint64_t executedBefore = 0;
        bool countable = true; // no slice due among its instructions
        uint64_t instructions = 0;
        const char *routine = "";
    };
    enum class Routine : uint8_t { kAlpha, kColour };
    uint32_t standIn(x86::Cpu &cpu, Routine routine);
    uint32_t runCopy(x86::Cpu &cpu, Routine routine);
    uint32_t check(x86::Cpu &cpu);
    void differs(const Predicted &p, const char *what, const std::string &values);
    AlphaFitInput readAlpha(const x86::Cpu &cpu) const;
    ColourFitInput readColour(const x86::Cpu &cpu) const;

    Mode _mode = Mode::kNative;
    bool _exactSlices = true;
    uint32_t _moved = 0; // the module's base, less the one it's built for
    std::array<uint32_t, 2> _copies{};
    std::map<uint32_t, Predicted> _predicted; // compare mode's, by the stack pointer at the call
    Counts _counts;
};

} // namespace reluva::nightfire
