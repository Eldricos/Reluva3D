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

/**
 * The UTF-16 text at `address`, to its NUL or `max` characters, in the PC's
 * code page (Cpu::codePage; '?' for what that lacks).
 */
std::string wideString(const Cpu &cpu, uint32_t address, size_t max = 4096);
/**
 * Writes text in the PC's code page as UTF-16, cut to fit `size` characters
 * with its NUL. False if there's no room at all.
 */
bool writeWide(Cpu &cpu, uint32_t address, std::string_view text, uint32_t size);

/** Text in the PC's code page as UTF-16: a unit for each of its characters, U+FFFD for bytes that stand for none. */
std::u16string wideUnits(const Cpu &cpu, std::string_view text);
/** UTF-16 as text in the PC's code page, '?' for each unit that lacks. */
std::string narrowText(const Cpu &cpu, std::u16string_view units);

/** GetStringType's CT_CTYPE1 flags for an ASCII character, 0 for any other. */
uint16_t asciiType(uint32_t ch);

/** The bytes that text of `characters` in the PC's code page may take. */
uint32_t narrowRoom(const Cpu &cpu, uint32_t characters);

/**
 * A printf format applied as formatPrintf does, whose arguments may be
 * UTF-16 text (%ls, %S, %lc...), taken in the PC's code page. In a `wide`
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
