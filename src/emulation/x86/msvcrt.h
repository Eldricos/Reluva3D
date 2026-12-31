// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/win32.h"

#include <cstdint>
#include <string>

namespace reluva::x86 {

/**
 * Stands in for MSVCRT.dll, the C runtime Windows shares between programs
 * built with Visual C++ (programs that link it dynamically rather than
 * carrying their own): memory, strings, characters, numbers, formatted
 * text, files (through the process's), time, Visual C++'s rand, maths, and
 * the start-up and exception-frame helpers compiled code calls. Written
 * from Microsoft's documentation of each function; where the documentation
 * leaves a result open, Visual C++'s behaviour of the time is followed and
 * said so.
 */
void addMsvcrt(Win32Process &process);

/**
 * Stands in for MSVCRT.dll as Windows XP has it, version 7.0: addMsvcrt's
 * and what programs find in it besides, which is addMsvcr70's below; and
 * the table of open files that msvcirt.dll of the same version reads for
 * itself. Not with addMsvcrt; after the process's drives and threads.
 */
void addMsvcrtXp(Win32Process &process);

/**
 * Stand in for MSVCR70.dll and MSVCR71.dll, the C runtimes of Visual C++
 * .NET 2002 and 2003, which their programs came with: all of MSVCRT.dll's
 * above, and what these programs call besides (start-up, type information,
 * longjmp, UTF-16 and multibyte text, files by number, 64-bit times). Each
 * has its own state. An engine asks for the one its program imports, after
 * the process's drives and threads (addDrive, useHostThreads).
 */
///@{
void addMsvcr70(Win32Process &process);
void addMsvcr71(Win32Process &process);
///@}

/**
 * scanf's conversions applied to `input`, storing through the pointers on
 * the emulated stack from `args` on: d i u o x X f e E g G (with h, l, L,
 * I64), s c [set] n % and *, with widths. Returns the number of items
 * stored, or -1 if the input ended before the first.
 * @param used How much of the input was taken, if asked for.
 */
int scanFormat(Cpu &cpu, const std::string &input, const std::string &format, uint32_t args, size_t *used = nullptr);

} // namespace reluva::x86
