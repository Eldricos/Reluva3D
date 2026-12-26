// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace reluva {

/**
 * What kind of program a DOS file is: its format, the DOS extender it's
 * bound to or asks for, and the packer it was squeezed with, as far as
 * their marks tell (docs/common/dos-programs.md). For counting a player's
 * games by what running them would take.
 */
struct DosProgram {
    enum class Format {
        kNone,    // not a program known here
        kCom,     // a .COM file, which has no header
        kMz,      // real mode
        kNe,      // 16-bit Windows or OS/2
        kPe,      // 32-bit Windows, or a DOS extender's PE (WDOSX, Phar Lap TNT)
        kLe,      // DOS/4GW, PMODE/W, DOS/32A, CauseWay and others; Windows' VxDs
        kLx,      // OS/2 2's, and some DOS extenders'
        kCoff,    // DJGPP's, after its go32 stub
        kPharLap, // Phar Lap's 386|DOS-Extender .EXP (MP, P2, P3)
        kBw,      // Rational's DOS/16M (BW)
    };
    Format format = Format::kNone;
    bool appended = false; // kMz: bytes after what DOS loads (an overlay, debug information)
    std::string extender;  // empty: none known
    std::string packer;    // empty: none known

    /** The class, as a count of a library has it: "LE, DOS/4GW", "MZ real mode, packed with PKLITE". */
    std::string describe() const;
};

/**
 * What a file is. Its name gives only whether a file with no header is a
 * .COM program.
 */
DosProgram classifyDosProgram(std::span<const uint8_t> file, std::string_view name);

} // namespace reluva
