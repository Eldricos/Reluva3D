// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/dos/host.h"
#include "engines/engine.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace reluva::dos {

/** Instructions a second a processor is held to, by its setting's value; 0 for "max". */
uint64_t speedLimit(const std::string &value);

/**
 * The DOS machine's settings, offered for every DOS game
 * (docs/engines/dos/README.md#the-machines-settings): the processor's
 * speed, the sound card, the joystick, the memory and the MIDI
 * instruments.
 */
std::vector<GameOption> machineOptions();

/**
 * Sets `options`' machine as a game's settings ask, a value not known
 * taken as the default; before a game's own options, which may write
 * the card into its settings file. Fails only if the MIDI instruments
 * can't be read, the rest set all the same.
 */
Error machineSettings(const std::map<std::string, std::string> &settings, HostOptions &options);

} // namespace reluva::dos
