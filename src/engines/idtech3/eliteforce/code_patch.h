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

namespace reluva::idtech3::eliteforce {

/**
 * Applies the approved patches to `program` (single player's DLL, its
 * name normalized) to it as loaded from `file`, before its start-up
 * runs. A patch's addresses are the DLL's as a disassembler shows it, at
 * the base it asks for, and are moved with it if it was loaded elsewhere.
 * Patches to the other DLL are left out.
 * @param say Told of each patch applied, a line each; may be null.
 * @return The first that can't be applied (applyContentCodePatch), naming
 *         its mod and file.
 */
Error patchModule(x86::Cpu &cpu, const x86::Win32Process::Module &module, std::string_view program,
                  const std::vector<uint8_t> &file, const std::vector<ContentApprovedPatch> &patches,
                  const std::function<void(const std::string &)> &say);

} // namespace reluva::idtech3::eliteforce
