// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/starfighter/host/controls.h"

#include <filesystem>
#include <string>

namespace reluva::x86 {
class Win32Process;
}

namespace reluva::starfighter {

/** The size the game draws at: one the emulator's display lists, or it stops with a message. */
struct DisplaySize {
    int width = 640;
    int height = 480;
};

/**
 * Fills the registry as the game's installer does, for a game installed in
 * `gameFolder` (the one with Europa.exe, no backslash at its end). Without
 * these the engine has no renderer, sound or input to load.
 */
void installRegistry(x86::Win32Process &process, const std::string &gameFolder, DisplaySize display,
                     const ProgKeys &keys = installedKeys());

/**
 * Keeps what the program itself writes under its key of HKEY_CURRENT_USER
 * in `file`, as it writes it, and puts back what an earlier run left there.
 */
void keepRegistry(x86::Win32Process &process, const std::filesystem::path &file);

} // namespace reluva::starfighter
