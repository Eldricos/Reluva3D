// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/win32.h"

namespace reluva::x86 {

/**
 * Loads Reluva's own MSVCP71.dll (runtime/msvcp71.cpp, built into the
 * program) into the process: the C++ library of Visual C++ .NET 2003
 * (7.1), for programs that import it. Its imports are MSVCR71's and
 * KERNEL32's, so addMsvcr71() comes first; load it before the modules that
 * import from it, and attach it before theirs too.
 * @param out The module loaded, or null if it failed.
 */
Error loadMsvcp71(Win32Process &process, const Win32Process::Module *&out);

} // namespace reluva::x86
