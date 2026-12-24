// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::x86 {

/** The UTF-16 text at `address`, to its NUL or `max` characters, as Windows-1252 ('?' for what that lacks). */
std::string wideString(const Cpu &cpu, uint32_t address, size_t max = 4096);
/**
 * Writes Windows-1252 text as UTF-16, cut to fit `size` characters with its
 * NUL. False if there's no room at all.
 */
bool writeWide(Cpu &cpu, uint32_t address, std::string_view text, uint32_t size);

/**
 * A printf format applied as formatPrintf does, whose arguments may be
 * UTF-16 text (%ls, %S, %lc...), taken as Windows-1252. In a `wide`
 * function's format %s and %c are UTF-16 and %S and %C aren't; in a narrow
 * one's, the other way round.
 */
std::string formatWideArguments(Win32Process &process, std::string format, uint32_t args, bool wide);

/** Memory of the process's for the length of one call: freed when this goes. */
class Scratch {
public:
    explicit Scratch(Win32Process &process) : _process(process) {}
    ~Scratch();
    Scratch(const Scratch &) = delete;
    Scratch &operator=(const Scratch &) = delete;
    /** A block of zeros; 0 if there's no room. */
    uint32_t block(uint32_t size);
    /** Text with its NUL. */
    uint32_t text(std::string_view s);

private:
    Win32Process &_process;
    std::vector<uint32_t> _blocks;
};

} // namespace reluva::x86
