// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_file.h"
#include "audio/sound.h"
#include "engines/strata/game/things.h"

#include <array>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::strata {

/**
 * Every sound effect: Strata's own, made by synthesis as it starts,
 * replaced by a project's sounds/ folder (a WAV, OGG, FLAC, MP3 or VOC
 * named after the sound: pistol.wav).
 */
class SoundBank {
public:
    /** Strata's own sounds. */
    SoundBank();
    /** Replaces sounds with the files in `dir`; files that can't be read get a line in `warnings`. */
    void loadFolder(const std::filesystem::path &dir, std::vector<std::string> &warnings);
    /** A sound, never null (kNone's is silent). */
    std::shared_ptr<const audio::Sound> get(Sound s) const { return _sounds[size_t(s)]; }

private:
    std::array<std::shared_ptr<const audio::Sound>, size_t(Sound::kCount)> _sounds;
};

/** The names of the music Strata makes itself, for a map's music: "@pulse" and the like. */
std::vector<std::string> builtInMusic();

/**
 * One of builtInMusic()'s pieces, composed for General MIDI by rules and a
 * seed from its name: a minute or two that loops. nullptr for a name it
 * doesn't know.
 */
std::shared_ptr<audio::MidiFile> composeMusic(std::string_view name);

} // namespace reluva::strata
