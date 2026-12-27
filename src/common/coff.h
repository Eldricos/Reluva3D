// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva {

/**
 * A DJGPP v2 program: a 386 COFF image with a.out's ZMAGIC header, after
 * its go32 stub or alone (docs/common/coff.md). Offsets are from the
 * file's start.
 */
struct CoffImage {
    struct Section {
        std::string name;
        uint32_t address = 0; // where it goes, in the program's own addresses
        uint32_t size = 0;
        uint32_t offset = 0; // its bytes in the file; none for .bss
        uint32_t flags = 0;  // kText, kData or kBss
        bool stored() const { return !(flags & kBss); }
    };
    static constexpr uint32_t kText = 0x20;
    static constexpr uint32_t kData = 0x40;
    static constexpr uint32_t kBss = 0x80;
    /** The stub's information block's size, as a DJGPP v2 stub has it. */
    static constexpr size_t kStubInfoBytes = 0x54;

    uint32_t start = 0; // the COFF header, after the stub; 0 without one
    uint32_t entry = 0;
    std::vector<Section> sections;
    /** The stub's information block ("go32stub, v 2.0"), as the file has it; empty without a stub. */
    std::vector<uint8_t> stubInfo;

    /** The end of the last section, in the program's addresses. */
    uint32_t end() const;
};

/** Reads a DJGPP program's headers; fails if it isn't one. */
Error parseCoff(std::span<const uint8_t> file, CoffImage &image);

} // namespace reluva
