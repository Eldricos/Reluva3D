// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::audio {
class Mixer;
}

namespace reluva::x86 {
class Win32Process;
}

namespace reluva::yahtzee {

/** Canonical filename for a ripped track. */
std::string cdTrackStem(unsigned number);
/** The names a track's WAV or MP3 may have from a folder's top, in playback preference order. */
std::vector<std::string> cdTrackNames(unsigned number);
/** WAV and MP3 candidates for a track, in playback preference order. */
std::vector<std::filesystem::path> cdTrackFiles(const std::filesystem::path &folder, unsigned number);
/**
 * Serves MCI CD audio from numbered files on the game's drives
 * (retailFile): C:'s, then D:'s, a mod's among them.
 */
void addCdAudio(x86::Win32Process &process, audio::Mixer *mixer);

} // namespace reluva::yahtzee
