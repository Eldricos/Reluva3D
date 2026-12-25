// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/imuse.h"
#include "audio/mixer.h"
#include "common/archive.h"
#include "engines/jedi/formats/film.h"
#include "engines/jedi/game/film_player.h"
#include "engines/jedi/game/sound_levels.h"

#include <memory>
#include <string>
#include <vector>

namespace reluva::jedi {

/** How many times as fast as written iMUSE plays, its fades too, as it counts its timer's ticks a little long. */
constexpr double kImuseSpeed = 6944e-6 / (8192 / 1193182.0);

/**
 * The sounds of the cut scenes, through the mixer as iMUSE plays them
 * (docs/engines/jedi/games/darkforces/systems/cut-scenes.md).
 */
class FilmSounds {
public:
    /** Without a mixer the sounds are read, but not heard. */
    explicit FilmSounds(audio::Mixer *mixer) : _mixer(mixer) {}
    ~FilmSounds() { stop(); }
    FilmSounds(const FilmSounds &) = delete;
    FilmSounds &operator=(const FilmSounds &) = delete;

    /**
     * Reads a film's sounds, each from the first archive that has it, and
     * fails if none has. One of another film's still playing is used again.
     */
    Error open(const Film &film, const std::vector<const Archive *> &archives);
    /** Does what the film says to one of them. */
    void obey(const FilmPlayer::SoundCommand &command);
    /** Lets time pass for the fades. */
    void advance(double seconds);
    /** How loud all of them are, up to audio::kImuseMaxVolume; heard as each is next started or changed. */
    void setAllVolume(int volume) { _allVolume = volume; }
    /** The film is over: its sounds stop, but for those that last until the next one's end. */
    void close();
    /** Stops them all, and forgets them. */
    void stop();

private:
    // One time a sound was started: iMUSE plays as many at once as are asked for.
    struct Playing {
        audio::SoundHandle handle = audio::kNoSound;
        int volume = audio::kImuseMaxVolume;
        int pan = kMiddlePan;
    };
    struct FilmSound {
        std::string file;
        std::shared_ptr<const audio::Sound> sound;
        bool voice = false;
        bool lasts = false;           // past the film's end
        std::vector<Playing> playing; // the newest first, some of them over
        audio::ImuseFade volume{audio::kImuseMaxVolume};
        audio::ImuseFade pan{kMiddlePan};
    };

    void play(FilmSound &sound);
    void stop(FilmSound &sound);
    Playing *newest(FilmSound &sound) const;
    void setVolume(FilmSound &sound, int volume);
    void setPan(FilmSound &sound, int pan);
    void fadeVolume(FilmSound &sound, int to, int steps);
    void fadePan(FilmSound &sound, int to, int steps);
    void send(const Playing &playing) const;

    audio::Mixer *_mixer;
    std::vector<FilmSound> _sounds;
    int _allVolume = audio::kImuseMaxVolume;
    double _clock = 0; // steps of a fade, less than 1
};

} // namespace reluva::jedi
