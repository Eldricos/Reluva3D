// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "engines/zero/formats/config.h"
#include "engines/zero/formats/packs.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace reluva::zero {

/**
 * Plays sounds by the game's own names for them: what a sound is made of,
 * how loud, and through which bus, is in the "snd_" chunks
 * (docs/engines/zero/games/swbf/formats/sounds.md).
 */
class SoundPlayer {
public:
    /** The mixer must outlive it. */
    explicit SoundPlayer(audio::Mixer &mixer) : _mixer(mixer) {}

    /** Learns the sounds and buses in a "snd_" chunk. */
    void learn(const ConfigItem &settings);
    /** Adds the samples and streams in a file. */
    Error addPacks(const std::filesystem::path &file);
    /** The number of a file's stream by name, from 1; 0 if there's none. */
    int streamNumber(const std::string &name) const;

    /** Plays a sound or a stream; false if it isn't known. */
    bool play(const std::string &name);
    /** Stops a sound, and whether it's playing. */
    ///@{
    void stop(const std::string &name);
    bool isPlaying(const std::string &name) const;
    ///@}
    /** Plays a stream after so many quarters of a second; `slot` 0 or 1 holds one waiting. */
    void playLater(const std::string &name, int slot, float quarters);
    /** Stops what a stream is playing. */
    void stopStream(int number);

    /** What plays over and over behind the menus; empty for nothing. */
    ///@{
    void setMusic(const std::string &name);
    bool isMusic(const std::string &name) const;
    ///@}
    /** The seconds between one piece of music and the next. */
    void setMusicInterval(float seconds) { _musicInterval = seconds; }

    /** Moves a bus to a loudness (0 to 1) over some seconds, from where it is or from `from`. */
    void fadeBus(const std::string &bus, float gain, float seconds, float from = -1);
    /** How loud the player wants music, effects, speech and all of it, 0 to 1. */
    void setVolumes(float music, float effects, float voice, float master);
    /** A bus's loudness now, with those it goes through. */
    float busGain(const std::string &bus) const;
    /** Turns all sound off or on. */
    void setEnabled(bool on);

    /** A frame: fades, waiting streams, and the next piece of music. */
    void update(float seconds);

private:
    struct Part {
        uint32_t id = 0; // a sample's or a stream segment's; of a layered sound, another sound's name
        float weight = 1;
    };
    struct Properties {
        enum class Kind : uint8_t { kSample, kStream, kLayered };
        Kind kind = Kind::kSample;
        uint32_t inherits = 0;
        float gain = 1;
        float gainDev = 0;
        float pitch = 1;
        float pitchDev = 0;
        float pan = 0;
        bool looping = false;
        bool inOrder = false; // the parts one after another, not one at random
        uint32_t bus = 0;
        uint32_t stream = 0;
        std::vector<Part> parts;
        size_t next = 0;
    };
    struct Bus {
        uint32_t parent = 0;
        float gain = 1;   // as the game has it
        float volume = 1; // the player's
        float fade = 1;
        float fadeFrom = 1;
        float fadeTo = 1;
        float fadeTime = 0;
        float fadeLength = 0;
    };
    struct Playing {
        audio::SoundHandle handle{};
        uint32_t bus = 0;
        float gain = 1;
        uint32_t stream = 0; // 0 for a sample
        uint32_t name = 0;
    };
    struct Waiting {
        std::string name;
        float seconds = 0;
    };
    static uint32_t rootBus();
    float gainOf(uint32_t bus) const;
    void learnOne(const ConfigItem &item, Properties::Kind kind);
    bool playNamed(uint32_t name, int depth);
    size_t choose(Properties &properties);
    std::shared_ptr<const audio::Sound> load(const Properties &properties, uint32_t id);
    int volumeOf(const Playing &playing) const;

    audio::Mixer &_mixer;
    std::map<uint32_t, Properties> _sounds;
    std::map<uint32_t, Bus> _buses;
    std::vector<Pack> _packs;
    std::map<uint32_t, std::pair<size_t, size_t>> _samples; // id: pack, item
    std::map<uint32_t, std::shared_ptr<const audio::Sound>> _loaded;
    std::vector<Playing> _playing;
    std::array<Waiting, 2> _waiting;
    uint32_t _music = 0;
    float _musicInterval = 10;
    float _musicPause = 0;
    bool _enabled = true;
    std::mt19937 _random;
};

} // namespace reluva::zero
