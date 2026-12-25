// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_file.h"
#include "audio/sound.h"
#include "engines/strata/game/things.h"

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::strata {

/**
 * Every sound effect: Strata's own, made by synthesis as it starts,
 * replaced by a project's sounds/ folder (a WAV, OGG, FLAC, MP3 or VOC
 * named after the sound: pistol.wav), which may add new ones under
 * names of its own, for its things.ini.
 */
class SoundBank {
public:
    /** Strata's own sounds. */
    SoundBank();
    /**
     * Replaces sounds with the files in `dir`, and adds those named
     * otherwise, numbered as soundNames() has them; files that can't be
     * read get a line in `warnings`, and a new sound of theirs is silent.
     */
    void loadFolder(const std::filesystem::path &dir, std::vector<std::string> &warnings);
    /** A sound, never null: kNone's, and one past those there are, is silent. */
    std::shared_ptr<const audio::Sound> get(Sound s) const {
        return size_t(s) < _sounds.size() ? _sounds[size_t(s)] : _sounds[0];
    }
    /** Every sound's name, by its number, for ThingCatalog::applyOverrides. */
    const std::vector<std::string> &names() const { return _names; }

private:
    std::vector<std::shared_ptr<const audio::Sound>> _sounds;
    std::vector<std::string> _names;
};

/**
 * The names of every sound by number: Strata's own (soundName()), then
 * the names, in lower case and sorted, of the sound files in `dir` that
 * aren't one of those, up to Sound's 65,535.
 */
std::vector<std::string> soundNames(const std::filesystem::path &dir);

/** The names of the music Strata makes itself, for a map's music: "@pulse" and the like. */
std::vector<std::string> builtInMusic();

/**
 * One of builtInMusic()'s pieces, composed for General MIDI by rules and a
 * seed from its name: a minute or two that loops. nullptr for a name it
 * doesn't know.
 */
std::shared_ptr<audio::MidiFile> composeMusic(std::string_view name);

} // namespace reluva::strata
