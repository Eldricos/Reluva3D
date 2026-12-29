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
 * A function of a program's, run by a host function in its place
 * (Cpu::replaceFunction) once its bytes are found to be those named
 * (docs/common/x86/replaced-functions.md).
 */
struct FunctionReplacement {
    std::string module; ///< The module it's in, as loaded ("UT2003.exe"), ignoring case.
    uint32_t rva = 0;   ///< Its first byte, from the module's base.
    uint32_t length = 0;
    /** MD5 of its bytes as in the module's file: those relocated taken back to its preferred base. */
    std::string md5;
    std::string with; ///< The host function's id (hostFunction).
};

/** A host function a program's may be replaced with. */
struct HostFunction {
    std::string_view id;
    Cpu::ReplacedFn fn = nullptr;
    uint32_t popBytes = 0; ///< What the function's return pops: 0 for cdecl.
};

/** The host function by that id, or null. */
const HostFunction *hostFunction(std::string_view id);

/**
 * MD5 of a loaded module's bytes, `length` from `rva`, in lower-case hex, as
 * in its file: each 32-bit value its relocations moved taken back to the
 * preferred base. Empty if they aren't all in memory.
 */
std::string functionMd5(const Cpu &cpu, const Win32Process::Module &module, uint32_t rva, uint32_t length);

/**
 * Replaces each of `list` that's in `module` and whose bytes match.
 * @return For each of them that's in it and isn't replaced, why: for the log.
 */
std::vector<std::string> replaceFunctions(Cpu &cpu, const Win32Process::Module &module,
                                          const std::vector<FunctionReplacement> &list);

} // namespace reluva::x86
