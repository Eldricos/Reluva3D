// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "audio/sound.h"

#include <array>
#include <filesystem>
#include <memory>
#include <string>

namespace reluva::audio {
class MidiPlayer;
}

namespace reluva::platformer {

/** The sounds the game makes. */
enum class Sfx {
    kJump,
    kLand,
    kPogo,
    kShoot,
    kShotHit,
    kPoints,
    kDrop,
    kLife,
    kKey,
    kAmmo,
    kGoal,
    kDoor,
    kSwitch,
    kDie,
    kStun,
    kLedge,
    kExit,
    kMenuMove,
    kMenuPick,
    kEnter,
    kCheckpoint,
    kNoAmmo,
    kTeleport,
    kBump,
    kCount
};

/** A sound's name: its file's in a game's sounds/ folder, without ".wav". */
const char *sfxName(Sfx sfx);

/**
 * The engine's own sound for `sfx`: square waves stepped and swept in
 * pitch, as a PC's speaker would play them (docs/engines/platformer/systems/sound.md).
 */
audio::Sound makeBuiltinSound(Sfx sfx, int rate);

/**
 * The game's sound and music, through the mixer: each sound the game's own
 * (sounds/<name>.wav) or else the engine's, and MIDI music (.mid files in music/)
 * on the FM synthesizer. Without a mixer, as in the tests, it's silent but
 * for counting what it was asked to play.
 */
class SoundPlayer {
public:
    /** With the mixer to play through (null: none), the game's folder to look for its own sounds in. */
    SoundPlayer(audio::Mixer *mixer, const std::filesystem::path &gameDir);
    ~SoundPlayer();

    /** Plays a sound, unless sounds are switched off. */
    void play(Sfx sfx);
    /**
     * Plays a file of the game's music/ folder, looping, in place of any
     * playing; the same one goes on as it is. Empty, or with music switched
     * off, stops it.
     */
    void music(const std::string &file);
    /** Whether the sounds and the music are on (the game's Options). */
    ///@{
    void setSoundOn(bool on) { _soundOn = on; }
    void setMusicOn(bool on);
    bool soundOn() const { return _soundOn; }
    bool musicOn() const { return _musicOn; }
    ///@}
    /** Holds the music where it is, or plays on (the game paused). */
    void pauseMusic(bool paused);
    /** How many sounds it has been asked to play, of each; for the tests. */
    int played(Sfx sfx) const { return _played[size_t(sfx)]; }
    /** The music file playing; empty for none. */
    const std::string &playing() const { return _musicFile; }

private:
    void startMusic();

    audio::Mixer *_mixer;
    std::filesystem::path _dir;
    std::array<std::shared_ptr<const audio::Sound>, size_t(Sfx::kCount)> _sounds;
    std::array<int, size_t(Sfx::kCount)> _played{};
    std::array<audio::SoundHandle, size_t(Sfx::kCount)> _handles{};
    std::shared_ptr<audio::MidiPlayer> _music;
    audio::SoundHandle _musicHandle = audio::kNoSound;
    std::string _wanted;    // what the game asked for, played while the music is on
    std::string _musicFile; // what's playing
    bool _soundOn = true;
    bool _musicOn = true;
};

} // namespace reluva::platformer
