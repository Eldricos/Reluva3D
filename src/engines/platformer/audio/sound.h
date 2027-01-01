// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_player.h"
#include "audio/mixer.h"
#include "audio/sound.h"
#include "audio/speaker.h"

#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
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
    kHurt,     // a hit that leaves health
    kHealth,   // health or a Health Up taken
    kWeapon,   // a weapon taken, or another taken in hand
    kBoost,    // a boost taken
    kBoostEnd, // and its time run out
    kItem,     // an item taken to carry, or another chosen
    kBombDown, // a bomb put down or thrown
    kBlast,    // and blowing up
    kBoxHit,   // a box hit, not yet open
    kBoxOpen,  // and opened
    kDeviceHit,
    kDeviceDown, // destroyed
    kLetter,     // a bonus letter taken
    kWord,       // and the last of its word, all in order
    kCrush,      // a crusher meeting the floor
    kRumble,     // a screen shake begun
    kCount
};

/** A sound's name: its file's in a game's sounds/ folder, without its extension. */
const char *sfxName(Sfx sfx);

/**
 * A game's own file for `sfx`: sounds/<name> with the first of
 * kSoundExtensions there is, in any case, readable or not; empty for none.
 */
std::filesystem::path ownSoundFile(const std::filesystem::path &gameDir, Sfx sfx);

/** Whether a game has its own sound for `sfx` (ownSoundFile). */
bool hasOwnSound(const std::filesystem::path &gameDir, Sfx sfx);

/**
 * What in a game's sounds/ and music/ folders the engine passes over, a
 * sentence each, for Check: a sound file not named as a sound (with the
 * name it's nearest, if one is near), of a kind the engine doesn't read,
 * passed over for another of the same name, or that can't be played; music
 * of a kind it doesn't play, or that can't be read as its kind.
 */
std::vector<std::string> soundFileProblems(const std::filesystem::path &gameDir);

/**
 * The engine's own sound for `sfx`: square waves stepped and swept in
 * pitch, as a PC's speaker would play them (docs/engines/platformer/systems/sound.md).
 */
audio::Sound makeBuiltinSound(Sfx sfx, int rate);

/** The file beside game.ini with a game's own PC-speaker sounds, a line each (sound.md). */
constexpr const char *kSpeakerFile = "speaker.txt";
/** The ticks a second of the speaker sounds' steps. */
constexpr int kSpeakerTicks = 140;

/**
 * The engine's PC-speaker sound for `sfx`, as steps of kSpeakerTicks a
 * second: one square wave, stepped and swept in pitch, on or off.
 */
std::vector<audio::SpeakerStep> builtinSpeakerSteps(Sfx sfx);

/**
 * How much a sound matters on the speaker, 0 to 3: it cuts the one
 * sounding only if that one's is no higher.
 */
int speakerPriority(Sfx sfx);

/**
 * A game's own speaker sounds, read from its kSpeakerFile: by Sfx, empty
 * where it has none. What it passes over is added to `problems`, a
 * sentence each, for Check.
 */
std::array<std::vector<audio::SpeakerStep>, size_t(Sfx::kCount)>
readSpeakerFile(const std::filesystem::path &gameDir, std::vector<std::string> *problems = nullptr);

/** What of a game's kSpeakerFile the engine passes over, for Check (readSpeakerFile). */
std::vector<std::string> speakerFileProblems(const std::filesystem::path &gameDir);

/** A speaker sound as the game plays it: at kSpeakerTicks, as loud as the engine's others, softened a little. */
audio::Sound makeSpeakerSound(const std::vector<audio::SpeakerStep> &steps, int rate);

/**
 * The game's sound and music, through the mixer: each sound the game's own
 * (ownSoundFile) or else the engine's; and music from music/, told by its
 * extension: MIDI on the player's instruments or the FM synthesizer, a
 * tracker module played as it's heard, looping as it does, or a recorded tune looped
 * whole (docs/engines/platformer/systems/sound.md). Without a mixer, as in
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

    /**
     * Plays a sound, unless sounds are switched off: with the speaker's,
     * on its one voice, unless what's sounding has a higher speakerPriority.
     */
    void play(Sfx sfx);
    /**
     * The speaker's sounds (the game's own from kSpeakerFile, else the
     * engine's), or else the sound card's (the game's own files, else the
     * engine's). The speaker's are made, and the file read, as they're
     * turned on, and with `reread` again even while they're on.
     */
    void setSpeaker(bool on, bool reread = false);
    /** Whether the speaker's sounds are played. */
    bool speaker() const { return _speaker; }
    /** Whether the game's kSpeakerFile gives `sfx`, as last read by setSpeaker. */
    bool ownSpeakerSound(Sfx sfx) const { return _ownBeeps[size_t(sfx)]; }
    /** The sound on the speaker's voice; none when it's silent, or there's no mixer. */
    std::optional<Sfx> speaking() const;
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
    std::shared_ptr<const audio::Sound> tune(const std::filesystem::path &path);

    audio::Mixer *_mixer;
    std::filesystem::path _dir;
    audio::MidiPlayer::MakeSynth _instruments;
    std::array<std::shared_ptr<const audio::Sound>, size_t(Sfx::kCount)> _sounds;
    std::array<int, size_t(Sfx::kCount)> _played{};
    std::array<audio::SoundHandle, size_t(Sfx::kCount)> _handles{};
    bool _speaker = false;
    std::array<std::shared_ptr<const audio::Sound>, size_t(Sfx::kCount)> _beeps;
    std::array<bool, size_t(Sfx::kCount)> _ownBeeps{};
    audio::SpeakerVoice _voice;
    Sfx _speaking = Sfx::kCount;
    std::shared_ptr<audio::MidiPlayer> _music;
    // The recorded tunes last played, by file, decoded: the title's and map's come round again and again.
    std::vector<std::pair<std::string, std::shared_ptr<const audio::Sound>>> _tunes;
    audio::SoundHandle _musicHandle = audio::kNoSound;
    std::string _wanted;    // what the game asked for, played while the music is on
    std::string _musicFile; // what's playing
    int _soundVolume = 100;
    int _musicVolume = 100;
};

} // namespace reluva::platformer
