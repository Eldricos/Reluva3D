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

/** A sound as the player will hear it. */
struct Heard {
    Sound sound = Sound::kNone;
    int volume = 0;    // 1 to audio::kMaxVolume
    int pan = 0;       // -audio::kMaxPan (left) to audio::kMaxPan
    float bearing = 0; // where it's from, radians from straight ahead, left positive: 0 for the player's own
    float muffle = 0;  // 0 as made to 1 heard through a wall: Mixer::setMuffle()'s
    bool local = false;
    std::vector<int> criers; // the monsters it's the cry of: the next cry of any of them cuts it short
};

/** Within this of the first (map units), the same sound started again in a frame is merged into it. */
constexpr float kMergeWithin = 128;
/** The most effects playing at once; past it, the quietest of the world's is cut, never the player's own. */
constexpr size_t kMaxVoices = 24;

/**
 * How sound gets through a level to where the player listens, for a
 * frame: by each sector, the shortest way to it through openings, and
 * whether that way goes through a shut one or one blocking sound.
 */
struct Acoustics {
    const Level *level = nullptr;
    std::vector<float> way;      // to where the way enters the sector; past kSilentBeyond for none
    std::vector<Vec2> entered;   // where it enters
    std::vector<uint8_t> shut;   // whether it passes a shut opening or one blocking sound
    audio::Mixer::Reverb reverb; // the listener's room's, on every effect
};

/** Past this, in map units of the way a sound goes, it isn't heard. */
constexpr float kSilentBeyond = 1800;
/** What a shut opening, or one blocking sound, adds to a way through it, in map units. */
constexpr float kShutCost = 320;

/**
 * How sound gets to `listener`, in `sector` of `level` (kNone: as if
 * there were no level); a ceiling of `sky` (TextureSet::sky()) is out of doors.
 */
Acoustics listen(const Level &level, int sector, Vec2 listener, int sky = kNone);

/**
 * A frame's sound `events` as heard from `listener` facing `angle`
 * (radians): those too far off to hear left out, and one sound started
 * again within kMergeWithin of its first, or the player's own again,
 * merged into the first, louder, as if the two were one source. With
 * `acoustics`, a sound's distance is the way it goes, round walls and
 * through doors, and one through a wall or a shut door is muffled.
 */
std::vector<Heard> hear(const std::vector<SoundEvent> &events, Vec2 listener, float angle,
                        const Acoustics *acoustics = nullptr);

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

    /** Plays a frame's sounds, as hear() has them, kMaxVoices at most at once, in the listener's room's reverb. */
    void play(const SoundBank &bank, const std::vector<SoundEvent> &events, Vec2 listener, float angle,
              const Acoustics *acoustics = nullptr);
    /** The volumes of the effects playing, in the order started (for tests). */
    std::vector<int> voices() const;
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
    struct Voice {
        audio::SoundHandle handle;
        int volume;
        bool local;
    };
    void startEffect(const SoundBank &bank, const Heard &h, const audio::Mixer::Reverb &reverb);
    std::vector<Voice> _playing;               // the effects started, some since ended
    std::map<int, audio::SoundHandle> _voices; // each monster's last cry, cut short by its next
    int _effects = 100;
    int _musicVolume = 70;
};

} // namespace reluva::strata
