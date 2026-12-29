// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game's sounds and music: WAV files played by name on 127 channels,
// and one music. See docs/engines/phoenixvr/games/shmummy/systems/sound.md.

#include "audio/mixer.h"
#include "audio/sound.h"
#include "common/types.h"
#include "engines/phoenixvr/game/folder.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::phoenixvr {

/**
 * The sounds playing, by their files' names (0x43cd60): 127 channels, a
 * new sound on a free one or, all taken, on the one playing longest; and
 * the music on a channel of its own (0x43d020). Without a mixer nothing is
 * heard, and a sound plays until it's stopped.
 */
class Sounds {
public:
    static constexpr int kChannels = 127;

    /** Playing through `mixer`, or heard nowhere without one. */
    explicit Sounds(audio::Mixer *mixer = nullptr) : _mixer(mixer) {}

    /** The folder the files are named in: the level's. */
    void setFolder(const Folder &folder) { _folder = folder; }

    /**
     * Plays a WAV file `loops` times, 0 over and over; each play after the first starts at the next step() after
     * the last ends.
     * @param volume From 0, audio::kMaxVolume as recorded.
     */
    Error play(const std::string &file, int loops, audio::SoundType type = audio::SoundType::kEffects,
               int volume = audio::kMaxVolume);

    /** Stops the sound of that file playing longest, if one is (0x43cef0). */
    void stop(const std::string &file);

    /** Stops every sound but the music (0x43cfe0). */
    void stopAll();

    /**
     * Plays a WAV file as the music, the music before stopped.
     * @param volume From 0, audio::kMaxVolume as recorded.
     */
    Error playMusic(const std::string &file, int loops, int volume = audio::kMaxVolume);

    /** Stops the music (0x43d100). */
    void stopMusic();
    /** Once a frame: a sound ended with plays left starts again on its channel (0x43cb60). */
    void step();

    /** How many sounds of that file are playing. */
    int playing(const std::string &file) const;

    /**
     * The files started since the last call, in order, each "sound <file>"
     * or "music <file>", for the tools to list.
     */
    std::vector<std::string> takeStarted();

    /** Whether the music is playing, and its file. */
    ///@{
    bool musicPlaying() const { return isPlaying(_music); }
    const std::string &music() const { return _music.name; }
    ///@}

private:
    struct Channel {
        std::string name; // the file, in lower case: the game's, in upper, matched the same
        audio::SoundHandle handle = audio::kNoSound;
        uint64_t started = 0; // in the order the sounds started
        bool used = false;
        int playsLeft = 0; // after this one; kept by the channel, as the game's count (+0x1ac)
        std::shared_ptr<const audio::Sound> sound;
        audio::SoundType type = audio::SoundType::kEffects;
        int volume = audio::kMaxVolume;
    };

    Error start(Channel &channel, const std::string &file, int loops, audio::SoundType type, int volume);
    void halt(Channel &channel);
    bool isPlaying(const Channel &channel) const;

    audio::Mixer *_mixer;
    Folder _folder;
    std::array<Channel, kChannels> _channels;
    Channel _music;
    uint64_t _started = 0;
    std::vector<std::string> _startedFiles;
    std::map<std::string, std::shared_ptr<const audio::Sound>> _decoded;
};

} // namespace reluva::phoenixvr
