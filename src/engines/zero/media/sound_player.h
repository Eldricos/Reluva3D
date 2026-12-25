// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "engines/zero/formats/packs.h"
#include "engines/zero/media/sound_settings.h"
#include "engines/zero/media/sound_space.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace reluva::zero {

/** Something SoundPlayer was asked to play, with all it's made of. */
using PlayId = uint32_t;
/** What there is when nothing was played. */
constexpr PlayId kNotPlayed = 0;

/**
 * Plays sounds by the game's own names for them, as its settings say
 * (docs/engines/zero/games/swbf/systems/sound.md).
 */
class SoundPlayer {
public:
    /** The mixer must outlive it. */
    explicit SoundPlayer(audio::Mixer &mixer) : _mixer(mixer) {}

    /** Learns the sounds and buses in a "snd_" chunk, or the music in a "mus_" one. */
    void learn(const ConfigItem &settings);
    /** All it has learnt. */
    const SoundSettings &settings() const { return _settings; }
    /** Adds the samples and streams in a file. */
    Error addPacks(const std::filesystem::path &file);
    /** The number of a file's stream by name, from 1; 0 if there's none. */
    int streamNumber(const std::string &name) const;
    /**
     * How many pieces of a stream may play at once, 1 without a call: as
     * often as the scripts have opened it.
     */
    void setStreamsOpen(uint32_t stream, size_t times) { _opened[stream] = times; }

    /**
     * Plays a sound or a stream, heard from `place` if it's one that has
     * places.
     * @return kNotPlayed if it isn't known, can't be heard from there, or by its own chance and interval isn't due.
     */
    PlayId play(uint32_t name, const std::optional<SoundPlace> &place = {});
    /** The same by its name, wherever it is: false if it wasn't played. */
    bool play(const std::string &name) { return play(hashName(name)) != kNotPlayed; }
    /** Plays a piece of a stream once those before it are done, the most important first. */
    void playInTurn(const std::string &name);
    /** Stops a sound, and whether it's playing. */
    ///@{
    void stop(const std::string &name);
    bool isPlaying(const std::string &name) const;
    void stop(PlayId id);
    bool isPlaying(PlayId id) const;
    ///@}
    /** Moves a sound. */
    void move(PlayId id, const SoundPlace &place);
    /** Gives a sound's graphs an input: "Speed", "Health". */
    void setInput(PlayId id, const std::string &input, float value);
    /** Makes a sound louder or quieter, and higher or lower, than it would be: times as much. */
    void tune(PlayId id, float gain, float pitch);
    /** Moves a sound's own loudness to `gain` (0 to 1) over some seconds, from `from`. */
    void fade(PlayId id, float from, float gain, float seconds);
    /** Says who hears what has a place. */
    void setListener(const SoundListener &listener) { _listener = listener; }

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
    ///@{
    void setEnabled(bool on);
    bool isEnabled() const { return _enabled; }
    ///@}

    /** A frame: fades, what's waiting, how each is heard now, and the next piece of music. */
    void update(float seconds);

private:
    using Sound = SoundSettings::Sound;
    /** A loudness on its way from one to another. */
    struct Fade {
        float now = 1;
        float from = 1;
        float to = 1;
        float time = 0;
        float length = 0;
        void start(float first, float last, float seconds);
        void update(float seconds);
    };
    struct BusState {
        float volume = 1; // the player's
        Fade fade;
        bool sounding = false;
    };
    struct SoundState {
        size_t next = 0;    // the part, of those that come in order
        double allowed = 0; // when it may play again
    };
    struct Playing {
        audio::SoundHandle handle = audio::kNoSound;
        PlayId id = kNotPlayed;
        uint32_t name = 0;
        uint32_t layer = 0;
        const Sound *sound = nullptr;
        const Sound *graphs = nullptr; // a parameterized sound's, for its layer
        float gain = 1;
        float pitch = 1;
        float ownGain = 1; // by tune()
        float ownPitch = 1;
        std::optional<SoundPlace> place;
        float rank = 0; // how much it matters now
    };
    struct Request { // a sound to play, or a layer waiting its turn
        PlayId id = kNotPlayed;
        uint32_t name = 0;
        uint32_t layer = 0;
        const Sound *graphs = nullptr;
        std::optional<SoundPlace> place;
        float seconds = 0;
    };
    struct Waiting {
        std::string name;
        float seconds = 0;
    };
    static uint32_t rootBus();
    float gainOf(uint32_t bus) const;
    bool playNow(const Request &request, int depth);
    bool isDue(uint32_t name, const Sound &sound);
    size_t choose(uint32_t name, const Sound &sound);
    std::shared_ptr<const audio::Sound> load(const Sound &sound, uint32_t id);
    size_t streamsPlaying(uint32_t stream) const;
    size_t streamsOpen(uint32_t stream) const;
    float distanceGain(const Sound &sound, const std::optional<SoundPlace> &place, const SoundFactors &factors) const;
    float rankOf(const Sound &sound, float gain) const;
    void place(Playing &playing);
    void rank();
    void updateBuses(float seconds);
    void updateWaiting(float seconds);
    void updateMusic(float seconds);

    audio::Mixer &_mixer;
    SoundSettings _settings;
    std::map<uint32_t, BusState> _buses;
    std::map<uint32_t, SoundState> _states;
    std::vector<Pack> _packs;
    std::map<uint32_t, std::pair<size_t, size_t>> _samples; // id: pack, item
    std::map<uint32_t, std::shared_ptr<const audio::Sound>> _loaded;
    std::map<uint32_t, size_t> _opened; // streams: how often
    std::vector<Playing> _playing;
    std::vector<Request> _delayed;
    std::vector<Request> _queue; // pieces of streams waiting for one to end
    std::map<PlayId, std::map<uint32_t, float>> _inputs;
    std::map<PlayId, Fade> _fades;
    std::array<Waiting, 2> _waiting;
    SoundListener _listener;
    PlayId _lastId = kNotPlayed;
    double _now = 0; // seconds
    uint32_t _music = 0;
    float _musicInterval = 10;
    float _musicPause = 0;
    bool _enabled = true;
    std::mt19937 _random;
};

} // namespace reluva::zero
