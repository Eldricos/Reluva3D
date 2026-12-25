// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_player.h"
#include "audio/mixer.h"
#include "common/system.h"
#include "engines/strata/content/sounds.h"
#include "engines/strata/game/world.h"
#include "engines/strata/project.h"

#include <map>
#include <memory>
#include <string>

namespace reluva::strata {

/**
 * The game's sound: effects placed by where they're made against where
 * the player listens, and a map's music, from the project's music/ folder
 * or composed (builtInMusic()).
 */
class AudioOut {
public:
    /** Starts the output. Without sound it stays silent, and says nothing. */
    void start(System &sys, const std::map<std::string, std::string> &settings);
    void stop(System &sys);

    /** The volumes, 0 to 100. */
    void setVolumes(int effects, int music);

    /** Plays a sound heard from `listener` facing `angle` (radians). */
    void play(const SoundBank &bank, const SoundEvent &e, Vec2 listener, float angle);
    /** Plays a sound as if at the ear: the menus'. */
    void playLocal(const SoundBank &bank, Sound s);
    /** Every effect stopped: the map ended, a game loaded. */
    void stopEffects();

    /**
     * Plays `name` for good, from the start, unless it's playing already:
     * a file of `project`'s music folder (MIDI, a tracker module, or a
     * recording) or a built-in piece. An empty name, or one that can't be
     * played, is silence.
     */
    void music(const Project &project, const std::string &name);
    /** Holds the music, or lets it go on. */
    void pauseMusic(bool paused);

private:
    std::unique_ptr<audio::Mixer> _mixer;
    bool _running = false;
    audio::MidiPlayer::MakeSynth _instruments;
    std::shared_ptr<audio::MidiPlayer> _midi;
    audio::SoundHandle _musicHandle = audio::kNoSound;
    std::string _musicName;
    std::map<int, audio::SoundHandle> _voices; // each monster's last cry, cut short by its next
    int _effects = 100;
    int _musicVolume = 70;
};

} // namespace reluva::strata
