// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_file.h"
#include "common/types.h"

#include <cstdint>
#include <vector>

namespace reluva::jedi {

/**
 * A piece of music (.gmd): a MIDI file of format 2 with iMUSE's messages
 * in it, behind a list of the programs it uses, which is passed over
 * (docs/engines/jedi/games/darkforces/formats/gmd.md).
 */
Error parseMusic(const std::vector<uint8_t> &data, audio::MidiTracks &out);

} // namespace reluva::jedi
