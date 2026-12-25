// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/system.h"
#include "engines/carmen/audio/tune_player.h"
#include "engines/carmen/game_data.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::carmen {

/** What the computer has for sound; besides these, there's always its speaker. */
enum class SoundDevice {
    kSoundBlaster, ///< Digitised sounds, and tunes on its FM chip at the same time.
    kAdLib,        ///< Tunes on its FM chip.
    kSpeaker,
};

/** The setting that says which, and its values: the words the original takes for them. */
///@{
constexpr const char *kSoundDevice = "sound_device";
constexpr const char *kSoundBlasterWord = "sblast";
constexpr const char *kAdLibWord = "adlib";
constexpr const char *kSpeakerWord = "stdsnd";
///@}

/** The one sound that's in the program: for what the player can't do. No other has this id. */
constexpr uint16_t kBeep = 1;

/**
 * The game's sounds and tunes, as the original plays them on each device
 * (docs/engines/carmen/systems/sound.md). How long each lasts goes by the
 * game's clock, whether or not there's anything to hear it on.
 */
class Sounds {
public:
    /** Starts the sound output, till this goes. @param settings The player's, with the device and the volume. */
    Sounds(System &sys, const GameData &data, const std::map<std::string, std::string> &settings);
    ~Sounds();
    Sounds(const Sounds &) = delete;
    Sounds &operator=(const Sounds &) = delete;

    /** Whether digitised sounds are played: the game has other sounds for some things if they aren't. */
    bool digitised() const { return _device == SoundDevice::kSoundBlaster; }

    /**
     * Plays a sound, in the version for the device, instead of those that can't go on with it.
     * @param rate How many samples a second, if it's digitised and that isn't what it says itself.
     */
    void play(uint16_t id, int rate = 0);
    /** Stops all there are. */
    void stop();
    /** The ids of those playing. */
    std::vector<uint16_t> playing() const;

    /** Whether they're heard. While they aren't, they go on all the same. */
    ///@{
    bool on() const { return _on; }
    void turn(bool on);
    ///@}

private:
    // One of each can play, if the device can do them at once.
    enum Kind : size_t { kSpeakerSound, kDigitisedSound, kTune, kKinds };
    struct Playing {
        uint16_t id = 0; // 0 for none
        bool repeats = false;
        uint64_t end = 0; // by the system's clock
        audio::SoundHandle handle = audio::kNoSound;
    };

    Error playSpeaker(uint16_t id, std::span<const uint8_t> data);
    Error playDigitised(uint16_t id, std::span<const uint8_t> data, int rate);
    Error playTune(uint16_t id, std::span<const uint8_t> data);
    bool isPlaying(Kind kind) const;
    void stop(Kind kind);
    void start(Kind kind, uint16_t id, bool repeats, double seconds);
    int volume() const { return _on ? audio::kMaxVolume : 0; }

    System &_sys;
    const GameData &_data;
    audio::Mixer _mixer;
    SoundDevice _device = SoundDevice::kSoundBlaster;
    std::shared_ptr<FMCard> _card; // none if the device hasn't got one
    bool _output = false;          // whether the mixer is heard
    bool _on = true;
    std::array<Playing, kKinds> _playing{};
};

} // namespace reluva::carmen
