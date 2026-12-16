// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_session.h"
#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::x86 {

/**
 * Applies the approved patches (P6.7) to `program`, a game's program or
 * DLL (its name normalized), as loaded from `file` into `module`, before
 * its start-up runs: what each host that runs a game's own code does.
 * A patch's addresses are the program's as a disassembler shows it, at
 * the base it asks for, and are moved with it if it was loaded
 * elsewhere; none may be outside its image. Patches to the game's other
 * programs are left out.
 * @param say Told of each patch applied, a line each; may be null.
 * @return The first that can't be applied (applyContentCodePatch), naming
 *         its mod and file.
 */
Error applyContentPatches(Cpu &cpu, const Win32Process::Module &module, std::string_view program,
                          const std::vector<uint8_t> &file, const std::vector<ContentApprovedPatch> &patches,
                          const std::function<void(const std::string &)> &say);

} // namespace reluva::x86
