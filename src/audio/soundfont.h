// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/dls.h"
#include "common/types.h"

#include <cstdint>
#include <span>

namespace reluva::audio {

/**
 * Reads a SoundFont 2 file (.sf2) as a DLS collection, which DlsSynth
 * plays: its presets the instruments, their zones the regions, all that
 * take a note sounding together (docs/common/audio/soundfont.md). Filters,
 * chorus, reverb and modulators are left out. Fails for one whose samples
 * are compressed.
 */
Error readSoundFont(std::span<const uint8_t> data, DlsCollection &out);

} // namespace reluva::audio
