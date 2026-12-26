// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "engines/jedi/game_files.h"
#include "engines/jedi/world/view.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::jedi {

/**
 * A mission's sounds, each read when it's first heard. Those from a place
 * are quieter the further it is, and heard from its side
 * (docs/engines/jedi/games/darkforces/systems/moving.md#sounds).
 */
class MissionSounds {
public:
    /** Without a mixer nothing is heard. What it's given has to outlive it. */
    MissionSounds(audio::Mixer *mixer, const GameFiles &files) : _mixer(mixer), _files(files) {}
    ~MissionSounds();
    MissionSounds(const MissionSounds &) = delete;
    MissionSounds &operator=(const MissionSounds &) = delete;

    /** How loud all of them are, up to audio::kImuseMaxVolume. */
    void setVolume(int volume);
    /** Holds them all where they are. */
    void pause(bool on);

    /** @return Its number, for stop() and move(); 0 if it isn't heard. */
    ///@{
    int play(const std::string &name, bool loops = false);
    int playAt(const std::string &name, const Vector3 &place, bool loops);
    ///@}
    void stop(int number);
    /** Puts one from a place somewhere else. @param part How much of its loudness is left, up to kOne. */
    void move(int number, const Vector3 &place, Fixed part = kOne);

    /** Hears them from somewhere else: those that go on for long follow. */
    void listenFrom(const Camera &ears);

private:
    /** How a sound reaches the ears. */
    struct Levels {
        int volume = 0;
        int pan = 0;
    };
    struct Playing {
        audio::SoundHandle handle = audio::kNoSound;
        Levels levels;
        Vector3 place;
        int most = 0; // its volume up close
        Fixed part = kOne;
        bool follows = false; // the ears, as they move
    };

    int start(const std::string &name, Playing playing, bool loops);
    std::shared_ptr<const audio::Sound> read(const std::string &name);
    Levels levelsOf(const Playing &playing) const;
    void send(const Playing &playing);

    audio::Mixer *_mixer;
    const GameFiles &_files;
    std::map<std::string, std::shared_ptr<const audio::Sound>> _sounds; // null for one that can't be read
    std::map<int, Playing> _playing;
    Camera _ears;
    int _allVolume = 0;
    int _last = 0;
};

} // namespace reluva::jedi
