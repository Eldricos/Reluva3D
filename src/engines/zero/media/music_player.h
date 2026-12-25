// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/media/sound_player.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::zero {

/**
 * Plays the music of a battle: of all that's asked for at a time, the most
 * important that has rested long enough, each fading in and out
 * (docs/engines/zero/games/swbf/systems/sound.md).
 */
class MusicPlayer {
public:
    /** The sounds must outlive it, and have learnt the "mus_" chunks. */
    explicit MusicPlayer(SoundPlayer &sounds) : _sounds(sounds) {}

    /** Asks for music, by name, until stop(); false if it isn't known. */
    bool start(const std::string &name);
    /** Wants it no more: it fades out if it's playing. */
    void stop(const std::string &name);
    /** Whether it's what's heard. */
    bool isPlaying(const std::string &name) const;
    /** A frame; before the sounds' own. */
    void update(float seconds);

private:
    struct Entry {
        uint32_t name = 0;
        const SoundSettings::Music *music = nullptr;
        PlayId playing = kNotPlayed;
        float played = 0; // seconds, as the others
        float rested = 0;
        float leaving = -1; // till it has faded out; below 0 when it isn't
        bool wanted = true;
    };
    void leave(Entry &entry);

    SoundPlayer &_sounds;
    std::vector<Entry> _entries;
};

} // namespace reluva::zero
