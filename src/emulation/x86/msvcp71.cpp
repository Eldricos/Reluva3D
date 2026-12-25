// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/msvcp71.h"

#include "emulation/x86/runtime/msvcp71_dll.h"

#include <vector>

namespace reluva::x86 {

Error loadMsvcp71(Win32Process &process, const Win32Process::Module *&out) {
    const std::vector<uint8_t> file(kMsvcp71Dll, kMsvcp71Dll + sizeof kMsvcp71Dll);
    return process.load("MSVCP71.dll", file, out);
}

} // namespace reluva::x86
