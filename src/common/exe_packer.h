// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <span>
#include <string>

namespace reluva {

/**
 * The executable packer a DOS program was squeezed with, by the marks the
 * packers leave in their output (docs/common/le.md): "PKLITE", "LZEXE",
 * "EXEPACK", "UPX" or "DOS/32A's LC". Empty if none is recognised, which
 * doesn't mean it isn't packed.
 *
 * @param program From the program's own header: an MZ one for the real-mode
 *        packers, which look only at it; any other bytes for UPX, whose mark
 *        is looked for anywhere.
 */
std::string findExePacker(std::span<const uint8_t> program);

} // namespace reluva
