// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_player.h"
#include "audio/mixer.h"
#include "audio/sound.h"

#include <array>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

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
    kTick, // a timed switch's or plate's time running out
    kSecret,
    kBreak, // a breakable tile broken
    kSpring,
    kSplash, // into water
    kSwim,
    kCount
};

/** A sound's name: its file's in a game's sounds/ folder, without ".wav". */
const char *sfxName(Sfx sfx);

/** Whether a game has its own sound for `sfx`, sounds/<name>.wav, in any case, readable or not. */
bool hasOwnSound(const std::filesystem::path &gameDir, Sfx sfx);

/**
 * What in a game's sounds/ and music/ folders the engine passes over, a
 * sentence each, for Check: a sound file not named as a sound
 * (with the name it's nearest, if one is near), one that isn't a WAV or
 * that can't be played, music that isn't MIDI or can't be read as it.
 */
std::vector<std::string> soundFileProblems(const std::filesystem::path &gameDir);

/**
 * The engine's own sound for `sfx`: square waves stepped and swept in
 * pitch, as a PC's speaker would play them (docs/engines/platformer/systems/sound.md).
 */
audio::Sound makeBuiltinSound(Sfx sfx, int rate);

/**
 * The game's sound and music, through the mixer: each sound the game's own
 * (sounds/<name>.wav) or else the engine's, and MIDI music (.mid files in music/)
 * on the player's instruments or the FM synthesizer. Without a mixer, as in
 * the tests, it's silent but for counting what it was asked to play.
 */
class SoundPlayer {
public:
    /**
     * Sets the mixer's effect and music volumes to full, as its own are
     * till setSoundVolume() and setMusicVolume() change them.
     * @param mixer What it plays through; null for none.
     * @param gameDir The game's folder, to look for its own sounds and music in.
     * @param instruments What the music plays on (audio::loadInstruments); empty for the FM synthesizer.
     */
    SoundPlayer(audio::Mixer *mixer, const std::filesystem::path &gameDir,
                audio::MidiPlayer::MakeSynth instruments = {});
    ~SoundPlayer();

    /** Plays a sound, unless sounds are switched off. */
    void play(Sfx sfx);
    /**
     * Plays a file of the game's music/ folder, looping, in place of any
     * playing; the same one goes on as it is. Empty, or with music switched
     * off, stops it.
     */
    void music(const std::string &file);
    /**
     * How loud the sounds and the music are, in percent (the game's
     * Options), through the mixer's volume for each; at 0 they're off, and
     * the music stops.
     */
    ///@{
    void setSoundVolume(int percent);
    void setMusicVolume(int percent);
    int soundVolume() const { return _soundVolume; }
    int musicVolume() const { return _musicVolume; }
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
    audio::MidiPlayer::MakeSynth _instruments;
    std::array<std::shared_ptr<const audio::Sound>, size_t(Sfx::kCount)> _sounds;
    std::array<int, size_t(Sfx::kCount)> _played{};
    std::array<audio::SoundHandle, size_t(Sfx::kCount)> _handles{};
    std::shared_ptr<audio::MidiPlayer> _music;
    audio::SoundHandle _musicHandle = audio::kNoSound;
    std::string _wanted;    // what the game asked for, played while the music is on
    std::string _musicFile; // what's playing
    int _soundVolume = 100;
    int _musicVolume = 100;
};

} // namespace reluva::platformer
