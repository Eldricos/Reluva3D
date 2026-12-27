// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/dos/files.h"
#include "emulation/pc/cmos.h"
#include "emulation/x86/cpu.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::dos {

/**
 * DOS's interrupt 21h for a 32-bit program on the 32-bit processor, as a
 * DOS extender passes it on (docs/common/dos/files.md): its file,
 * folder and drive functions on Files, the console's output, the date
 * and time, the version, the program's interrupt vectors and its end.
 * Pointers are DS:EDX and the like, linear at the segments' bases, and
 * counts are ECX's 32 bits, as DOS/4GW's extended functions take them.
 *
 * For Cpu::Dos::interrupt; the registers are the program's, and so are
 * the results: CF set and AX DOS's error code when a function fails.
 */
class Interrupt21 {
public:
    explicit Interrupt21(Files &files) : _files(files) {}
    Interrupt21(const Interrupt21 &) = delete;
    Interrupt21 &operator=(const Interrupt21 &) = delete;

    /**
     * Sees to `vector`: 21h, and 2Fh's multiplex, which nothing resident
     * answers; false for the others, to go through their gates.
     */
    bool interrupt(x86::Cpu &cpu, uint8_t vector);
    /**
     * The same from real mode, as DPMI's 0300h passes it on: DS and ES
     * real segments (their bases 16 times the selector), offsets and
     * counts 16 bits. 25h and 35h aren't given: real mode's vectors are
     * DPMI's.
     */
    bool realInterrupt(x86::Cpu &cpu, uint8_t vector);
    /**
     * Where 25h and 35h keep the program's vectors, when a DPMI host has
     * them (as its 0205h and 0204h); none, they're kept here, as gates.
     */
    std::function<void(x86::Cpu &cpu, uint8_t vector, uint16_t selector, uint32_t offset)> setVector;
    std::function<void(uint8_t vector, uint16_t &selector, uint32_t &base, uint32_t &offset)> getVector;

    /** What the program writes to the console: handles 1 and 2, and functions 02h, 06h and 09h. */
    std::function<void(std::string_view text)> output;
    /** The same text, for the screen: the machine's BIOS writes it as DOS's console driver does. */
    std::function<void(std::string_view text)> screen;
    /** The date and time functions 2Ah and 2Ch give; none, 1 January 1996 at midnight. */
    std::function<pc::Cmos::DateTime()> clock;
    /**
     * The time of day in hundredths of a second, for 2Ch, as DOS works it
     * out from the BIOS's ticks; none, clock()'s, in whole seconds.
     */
    std::function<uint32_t()> hundredths;
    /** What a drive ('A' to 'Z') is, for 4408h and 4409h; none, every drive is a local hard disk. */
    enum class Drive : uint8_t { kNone, kLocal, kCd };
    std::function<Drive(char drive)> driveKind;
    /** Called with a function (AH) and AL that aren't supported: the program gets error 1, invalid function. */
    std::function<void(uint8_t function, uint8_t al)> onUnsupported;
    /** What the program ended with (4Ch's AL, 00h's 0), once it has: the processor's run yields then. */
    std::optional<uint8_t> exitCode() const { return _exitCode; }
    /**
     * Where the disk transfer area is until the program sets one (1Ah):
     * DOS's is the program segment prefix's 80h, which the machine knows.
     */
    void setDta(uint16_t selector, uint32_t base, uint32_t offset) { _dta = {selector, base, offset}; }
    /** What 30h gives: DOS 5.0. */
    uint8_t versionMajor = 5;
    uint8_t versionMinor = 0;

private:
    struct Vector {
        uint16_t selector = 0;
        uint32_t base = 0;
        uint32_t offset = 0;
    };
    struct Search {
        std::vector<Files::Found> found;
        size_t next = 0;
    };

    bool function(x86::Cpu &cpu, uint8_t ah);
    void fail(x86::Cpu &cpu, int error);
    void succeed(x86::Cpu &cpu);
    // The result of one of Files' calls: AX (and EAX) the value, or the error.
    void give(x86::Cpu &cpu, int64_t result);
    // `size` bytes of the program's at `segment`'s base plus `offset`; empty if any is outside memory.
    std::span<uint8_t> memory(x86::Cpu &cpu, int segment, uint32_t offset, uint32_t size) const;
    // A NUL-terminated string there, at most DOS's 128 bytes.
    std::optional<std::string> string(x86::Cpu &cpu, int segment, uint32_t offset) const;
    void writeConsole(std::string_view text) const;
    // The next of a search's files into the DTA: false if there's none.
    bool findNext(x86::Cpu &cpu, uint32_t id);

    Files &_files;
    std::optional<uint8_t> _exitCode;
    int _lastError = 0;
    bool _real = false; // in realInterrupt
    std::array<Vector, 256> _vectors{};
    Vector _dta{0, 0, 0x80};              // where the DTA is: the program's DS:EDX when it set it
    std::map<uint32_t, Search> _searches; // by the id kept in a DTA
    uint32_t _nextSearch = 1;
};

} // namespace reluva::dos
