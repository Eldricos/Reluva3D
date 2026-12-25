// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/starfighter/host/controls.h"
#include "engines/starfighter/host/picture.h"

#include <filesystem>
#include <string>

namespace reluva::x86 {
class Win32Process;
}

namespace reluva::starfighter {

/**
 * Fills the registry as the game's installer does, for a game installed in
 * `gameFolder` (the one with Europa.exe, no backslash at its end). Without
 * these the engine has no renderer, sound or input to load.
 * @param display The size to draw missions at: one the display lists, or it stops with a message.
 */
void installRegistry(x86::Win32Process &process, const std::string &gameFolder, DisplaySize display,
                     const ProgKeys &keys = installedKeys());

/**
 * Keeps what the program itself writes under its key of HKEY_CURRENT_USER
 * in `file`, as it writes it, and puts back what an earlier run left there.
 */
void keepRegistry(x86::Win32Process &process, const std::filesystem::path &file);

} // namespace reluva::starfighter
