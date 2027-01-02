// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "audio/general_midi.h"
#include "common/types.h"

#include <filesystem>
#include <map>
#include <memory>
#include <string>

namespace reluva::audio {

/**
 * Where a game's MIDI plays, as the player chose it (settings::kMidiSynth):
 * every hosted API (midiOut, MCI's sequencer, the DOS machine's MPU-401)
 * plays on the one set of instruments this gives.
 * See docs/common/audio/general-midi.md.
 */
namespace midi_choice {

constexpr const char *kGeneral = "general"; ///< Reluva's General MIDI set (general_midi.h)
constexpr const char *kFm = "opl3";         ///< an OPL3's FM voices
constexpr const char *kFile = "file";       ///< settings::kMidiInstruments, a SoundFont or DLS file
constexpr const char *kWindows = "windows"; ///< the player's Windows' own gm.dls
constexpr const char *kPort = "port";       ///< settings::kMidiPort, an output of the player's computer (midi_port.h)

/** settings::kMidiMap's value for music written for a Roland MT-32. */
constexpr const char *kMt32 = "mt32";

/**
 * The instruments `settings` choose, or `fallback`'s (one of the above)
 * where they choose none. A file that can't be read, or a port that won't
 * open, gives `fallback`'s, and an error saying why.
 */
Error instruments(const std::map<std::string, std::string> &settings, const std::string &fallback,
                  std::shared_ptr<const MidiInstruments> &out);

/** The player's Windows' gm.dls (its drivers folder), where this is Windows and it's there; empty otherwise. */
std::filesystem::path windowsGmDls();

} // namespace midi_choice

} // namespace reluva::audio
