// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// An area's sounds as it's played: its music, its ambient loop, and the
// sounds its GIT places, each by its UTS
// (docs/engines/odyssey/games/kotor/systems/sounds.md).

#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/world/objects.h"

#include "audio/mixer.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace reluva::audio {
struct Sound;
}

namespace reluva::odyssey {

namespace kotor {
class Resources;
}

/** A sound a GIT places, with what its UTS says of it. */
struct PlacedSound {
    std::string tag;
    std::array<float, 3> position{};
    bool active = true;
    bool looping = false;    ///< One sound, played again and again with no gap.
    bool continuous = false; ///< Played again after each interval; else once.
    bool positional = true;  ///< Heard from where it is, else the same everywhere.
    bool random = false;     ///< Its sounds taken at random, else in turn.
    bool randomPosition = false;
    float elevation = 0; ///< Metres above its position.
    float minDistance = 1;
    float maxDistance = 10;
    float rangeX = 0; ///< How far from its position a random position may be, each way.
    float rangeY = 0;
    uint32_t interval = 0; ///< Milliseconds between one and the next.
    uint32_t intervalVariation = 0;
    int volume = 127; ///< 0 to 127.
    int volumeVariation = 0;
    std::vector<std::string> sounds; ///< Resrefs of WAV files.
};

/** The area's own sounds: rows of ambientmusic.2da and ambientsound.2da. */
struct AreaAudio {
    int musicDay = -1;
    int ambientDay = -1;
    int ambientDayVolume = 127; ///< 0 to 127.
    uint32_t musicDelay = 0;    ///< Milliseconds.
};

/** The GIT's AreaProperties. */
AreaAudio readAreaAudio(const GFF &git);
/** The GIT's SoundList, each with its UTS; one whose UTS can't be had is left out. */
std::vector<PlacedSound> readSounds(const GFF &git, const BlueprintReader &blueprints);
/**
 * How loud a positional sound is `distance` metres away: 1 to its
 * MinDistance, 0 from its MaxDistance on, falling evenly between.
 */
float loudness(const PlacedSound &sound, float distance);

/** An area's sounds playing on a mixer. */
class AreaSounds {
public:
    AreaSounds();
    ~AreaSounds();
    AreaSounds(const AreaSounds &) = delete;
    AreaSounds &operator=(const AreaSounds &) = delete;

    /**
     * Starts the music, the ambient loop and the looping sounds of the
     * area whose GIT is `git`, heard from `eye`; replaces any it played.
     */
    void start(audio::Mixer &mixer, const kotor::Resources &resources, const GFF &git, const std::array<float, 3> &eye,
               const std::array<float, 3> &forward);
    /** Lets `seconds` pass, the sounds heard from `eye` looking along `forward`. */
    void update(float seconds, const std::array<float, 3> &eye, const std::array<float, 3> &forward);
    /** Stops every sound it started. */
    void stop();

    /** How many it's playing now, and has started in all. */
    size_t playing() const;
    size_t started() const { return _started; }

private:
    struct Placed {
        PlacedSound sound;
        audio::SoundHandle loop = audio::kNoSound;
        double next = 0; // seconds, when it's next played
        size_t turn = 0; // the next of its sounds, taken in turn
        bool done = false;
    };
    std::shared_ptr<const audio::Sound> load(const std::string &resref);
    // Seconds it plays for; 0 if none played.
    double playOne(Placed &p, const std::array<float, 3> &eye, const std::array<float, 3> &forward);
    std::array<int, 2> heard(const PlacedSound &s, const std::array<float, 3> &at, int volume,
                             const std::array<float, 3> &eye, const std::array<float, 3> &forward) const;
    double gap(const PlacedSound &s);

    audio::Mixer *_mixer = nullptr;
    const kotor::Resources *_resources = nullptr;
    std::vector<Placed> _placed;
    std::vector<audio::SoundHandle> _handles; // every sound started, to stop them
    std::map<std::string, std::shared_ptr<const audio::Sound>> _loaded;
    double _time = 0;
    size_t _started = 0;
    std::mt19937 _random{0};
};

} // namespace reluva::odyssey
