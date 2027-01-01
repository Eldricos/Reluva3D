// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "engines/tgb/interface/interface.h"

#include <array>
#include <cstdint>
#include <future>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::tgb {

/** How long an Ogg Vorbis file plays, in milliseconds, by its headers alone; 0 if it isn't one. */
double vorbisLength(const std::vector<uint8_t> &file);

/** How loud a sound is, of 1, at a volume of 0 to 1 that a script gave it. */
float loudness(float volume);

/**
 * The sounds that scripts play, by their profiles
 * (docs/engines/tgb/games/majestymanor/systems/sound.md).
 *
 * Whether one is still playing goes by the game's time, so that a game
 * played without sound does the same things as one that's heard.
 */
class SoundBoard {
public:
    /** `mixer` is what they're heard by; null for not at all. */
    SoundBoard(Interface &interface, audio::Mixer *mixer);
    ~SoundBoard();

    /** Starts a sound by its profile's name, and gives its number; 0 if it can't be. */
    int32_t play(const std::string &profile);
    void stop(int32_t number);
    void stopAll();
    bool isPlaying(int32_t number) const;

    /** Lets time pass, in milliseconds. */
    void advance(uint32_t milliseconds);

private:
    static constexpr size_t kChannels = 32;

    using Decoded = std::shared_ptr<const audio::Sound>;
    struct Voice {
        int32_t number = 0;
        size_t channel = 0;
        float volume = 1;
        float share = 1; ///< Of its loudness, what each side gets.
        bool loops = false;
        bool hasStarted = false;
        double left = 0; ///< Milliseconds, if it doesn't loop.
        std::string file;
        audio::SoundHandle heard = audio::kNoSound;
    };

    void addFunctions(Machine &machine);
    float level(const Voice &voice) const;
    /** Lets what's playing be heard as it is now. */
    void hear();
    /** A sound once it's decoded, which is begun if it wasn't; null until then. */
    Decoded decoded(const std::string &file);
    void silence(Voice &voice);

    Interface &_interface;
    audio::Mixer *_mixer;
    bool _isOpen = false;
    int32_t _last = 0;
    float _master = 1;
    std::array<float, kChannels> _volumes = {};
    std::vector<Voice> _voices;                                               // in the order they were started
    std::map<std::string, std::shared_future<Decoded>, std::less<>> _decoded; // by their files' names
};

} // namespace reluva::tgb
