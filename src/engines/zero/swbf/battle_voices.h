// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/conquest.h"
#include "engines/zero/media/music_player.h"
#include "engines/zero/media/sound_player.h"

#include <array>
#include <string>
#include <vector>

namespace reluva::zero::swbf {

/**
 * What a player hears of how a battle goes: its music, the voices of their
 * side, and the command posts
 * (docs/engines/zero/games/swbf/systems/sound.md).
 */
class BattleVoices {
public:
    /** All must outlive it. */
    BattleVoices(SoundPlayer &sounds, const Conquest &conquest);
    ~BattleVoices();
    BattleVoices(const BattleVoices &) = delete;
    BattleVoices &operator=(const BattleVoices &) = delete;

    /** Goes on after the battle has, for a player of `team`; before the sounds' own. */
    void update(float seconds, int team, int player, const std::vector<ConquestEvent> &news);

private:
    // What a post sounds like now.
    struct Heard {
        std::string sound;
        PlayId playing = kNotPlayed;
    };
    void chooseMusic(int team);
    void setMusic(const std::string &name);
    void tellBonuses(float seconds, int team);
    void tellPost(const ConquestEvent &event, int team);
    void playPosts();

    SoundPlayer &_sounds;
    const Conquest &_conquest;
    MusicPlayer _musicPlayer;
    std::string _music;
    float _toBonuses = 5; // seconds until the sides' bonuses are told of
    int _team = 0;
    int _stage = -1;
    std::array<float, kTeams> _bleeding{}; // seconds until it's told again
    std::array<bool, kTeams> _toldLow{};
    std::vector<Heard> _posts;
};

} // namespace reluva::zero::swbf
