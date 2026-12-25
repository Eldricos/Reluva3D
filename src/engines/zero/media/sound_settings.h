// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/config.h"

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace reluva::zero {

/** Between which distances a sound is heard, in metres. */
struct SoundRange {
    float rollInDistance = 0; ///< Nearer than this it grows quieter again.
    float minimum = 0;        ///< To here it's at its loudest.
    float maximum = 1;        ///< Here it has faded out.
    float mute = 1;           ///< From here it isn't heard at all.
    float rollOff = 0;        ///< How much faster it fades at first; 0 is evenly.
};

/** What a sound's graphs change, each a factor of its own setting. */
struct SoundFactors {
    float gain = 1;
    float pitch = 1;
    float pan = 1;
    float minimum = 1;
    float maximum = 1;
    float mute = 1;
    float rollOff = 1;
    float rollInDistance = 1;
};

/**
 * What the "snd_" and "mus_" chunks say of sounds, by hashed names
 * (docs/engines/zero/games/swbf/formats/sounds.md).
 */
class SoundSettings {
public:
    /** A sample or a piece of a stream, and how likely it is among the others. */
    struct Part {
        uint32_t id = 0;
        float weight = 1;
    };
    /** One of the sounds a layered one plays at once. */
    struct Layer {
        uint32_t name = 0;
        uint32_t sound = 0;
        float delay = 0; ///< Seconds.
        float delayDev = 0;
    };
    /** A graph changing a layer of a sound: its input's and output's names. */
    struct Link {
        uint32_t layer = 0;
        uint32_t input = 0; ///< "Speed", "Health".
        uint32_t graph = 0;
        uint32_t output = 0; ///< "Gain", "Pitch".
    };
    /** What a name plays. */
    struct Sound {
        /** What it's made of. */
        enum class Kind : uint8_t { kSample, kStream, kLayered, kParameterized };
        Kind kind = Kind::kSample;
        /** How loud and how high, and how far each strays by chance, either way. */
        ///@{
        float gain = 1;
        float gainDev = 0;
        float pitch = 1;
        float pitchDev = 0;
        ///@}
        float pan = 0; ///< -1 (left) to 1, for what has no place.
        SoundRange range;
        bool placed = false; ///< Heard from where it is ("Mode3D").
        bool doppler = true;
        bool looping = false;
        bool inOrder = false; ///< The parts one after another ("CyclePlayback"), not by chance.
        bool startsAnywhere = false;
        /** The least time between two plays of it, in seconds. */
        ///@{
        float interval = 0;
        float intervalDev = 0;
        ///@}
        float probability = 1; ///< That it's played when asked for.
        float priority = 1;
        float bias = 0.5f; ///< How much priority counts against loudness, 0 to 1.
        uint32_t bus = 0;
        uint32_t stream = 0;
        std::vector<Part> parts;
        std::vector<Layer> layers;
        uint32_t layered = 0; ///< Of a parameterized one: the layered sound.
        std::vector<Link> links;
    };
    /** Something sounds go through, with a loudness for all of them. */
    struct Bus {
        uint32_t parent = 0;
        float gain = 1;
        uint32_t quietens = 0; ///< The bus that's quieter while this has something playing.
        float quieter = 0;     ///< By how much, 0 to 1.
        /** Seconds it takes to grow quieter, and to come back. */
        ///@{
        float leadIn = 0;
        float leadOut = 0;
        ///@}
    };
    /** Music for a moment of a battle. */
    struct Music {
        uint32_t sound = 0;
        float priority = 0;
        /** Seconds. */
        ///@{
        float fadeIn = 0;
        float fadeOut = 0;
        float shortestPlay = 0;
        float shortestPause = 0;
        ///@}
    };
    /** A graph's points, x and y. */
    using Graph = std::vector<std::pair<float, float>>;

    /** Learns what's in a chunk; of two things with one name, the first stays. */
    void learn(const ConfigItem &settings);

    /** What a name is; null without it. */
    ///@{
    const Sound *sound(uint32_t name) const;
    const Bus *bus(uint32_t name) const;
    const Music *music(uint32_t name) const;
    const Graph *graph(uint32_t name) const;
    ///@}
    /** All of a kind, by name. */
    ///@{
    const std::map<uint32_t, Sound> &sounds() const { return _sounds; }
    const std::map<uint32_t, Bus> &buses() const { return _buses; }
    const std::map<uint32_t, Music> &musics() const { return _musics; }
    ///@}
    /** Names things inherit from that weren't known by then. */
    const std::vector<uint32_t> &missingParents() const { return _missingParents; }

    /** What a parameterized sound's graphs make of a layer, with these inputs, by name. */
    SoundFactors factors(const Sound &sound, uint32_t layer, const std::map<uint32_t, float> &inputs) const;

private:
    void learnSound(const ConfigItem &item, Sound::Kind kind);

    std::map<uint32_t, Sound> _sounds;
    std::map<uint32_t, Bus> _buses;
    std::map<uint32_t, Music> _musics;
    std::map<uint32_t, Graph> _graphs;
    std::vector<uint32_t> _missingParents;
};

/** A graph's value: straight between its points, and level beyond them. 1 without any. */
float graphAt(const SoundSettings::Graph &graph, float x);

} // namespace reluva::zero
