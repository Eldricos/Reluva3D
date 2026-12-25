// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/battle_voices.h"

#include "common/fs.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>

namespace reluva::zero::swbf {

namespace {

constexpr float kBleedingEach = 30; // seconds

// A cue's threshold, in reinforcements.
bool isReached(const BattleCue &cue, const Team &team) {
    const float at = cue.isFraction ? cue.reinforcements * float(team.initial) : cue.reinforcements;
    return float(team.reinforcements) <= at;
}

// As the posts' voices call the sides; empty for those without.
const char *shortName(Side side) {
    switch (side) {
    case Side::kAlliance:
        return "All";
    case Side::kEmpire:
        return "Imp";
    case Side::kRepublic:
        return "Rep";
    case Side::kCis:
        return "Cis";
    default:
        return "";
    }
}

// A setting's sound, before what else the setting says of it.
std::string soundOf(const PostSetup &setup, const std::string &setting) {
    const std::string value = setup.value(setting);
    return value.substr(0, value.find(' '));
}

// What a post hums while a side holds it: "AmbientSound = cis com_blg_commandpost_baddie defer".
std::string humOf(const PostSetup &setup, Side side) {
    const std::string own = fs::toLower(shortName(side));
    const uint32_t setting = hashName("AmbientSound");
    for (const auto &[name, value] : setup.properties)
        if (name == setting && !own.empty() && fs::toLower(value).starts_with(own + " "))
            return value.substr(own.size() + 1, value.find(' ', own.size() + 1) - own.size() - 1);
    return {};
}

SoundPlace placeOf(const CommandPost &post) {
    SoundPlace out;
    out.position = originOf(post.place());
    return out;
}

} // namespace

BattleVoices::BattleVoices(SoundPlayer &sounds, const Conquest &conquest)
    : _sounds(sounds), _conquest(conquest), _musicPlayer(sounds), _posts(conquest.posts().size()) {
}

BattleVoices::~BattleVoices() {
    for (const Heard &post : _posts)
        _sounds.stop(post.playing);
}

void BattleVoices::setMusic(const std::string &name) {
    if (name == _music)
        return;
    if (!_music.empty())
        _musicPlayer.stop(_music);
    _music = name;
    if (!name.empty())
        _musicPlayer.start(name);
}

void BattleVoices::chooseMusic(int team) {
    if (team != _team) {
        _team = team;
        _stage = -1;
    }
    const Team &own = _conquest.team(team);
    if (const int winner = _conquest.winner(); winner != 0) {
        setMusic(winner == team ? own.setup->victoryMusic : own.setup->defeatMusic);
        return;
    }
    for (const BattleCue &cue : own.setup->music) {
        if (cue.stage <= _stage || !isReached(cue, own))
            continue;
        _stage = cue.stage;
        setMusic(cue.sound);
    }
}

void BattleVoices::tellPost(const ConquestEvent &event, int team) {
    const char *change = event.change == CommandPost::Change::kCaptured ? "Capture"
                         : event.change == CommandPost::Change::kLost   ? "Lost"
                                                                        : nullptr;
    if (event.kind != ConquestEvent::Kind::kPost || !change)
        return;
    const CommandPost &post = _conquest.posts()[size_t(event.post)];
    const bool captured = event.change == CommandPost::Change::kCaptured;
    if (const std::string sound = soundOf(post.setup(), captured ? "CapturedSound" : "LostSound"); !sound.empty())
        _sounds.play(hashName(sound), placeOf(post));
    const std::string own = shortName(_conquest.sideOf(team));
    const std::string voice = post.setup().value("VO_" + own + "_" + shortName(_conquest.sideOf(event.team)) + change);
    if (!voice.empty())
        _sounds.playInTurn(voice);
}

void BattleVoices::playPosts() {
    for (size_t i = 0; i < _posts.size(); ++i) {
        const CommandPost &post = _conquest.posts()[i];
        const char *setting = post.isContested() ? "DisputeSound"
                              : post.lost() > 0  ? "DischargeSound"
                              : post.taken() > 0 ? "ChargeSound"
                                                 : nullptr;
        const std::string sound = setting            ? soundOf(post.setup(), setting)
                                  : post.team() != 0 ? humOf(post.setup(), _conquest.sideOf(post.team()))
                                                     : std::string();
        Heard &heard = _posts[i];
        if (sound != heard.sound || sound.empty()) {
            _sounds.stop(heard.playing);
            heard = {sound, kNotPlayed};
        }
        if (!sound.empty() && !_sounds.isPlaying(heard.playing))
            heard.playing = _sounds.play(hashName(sound), placeOf(post));
    }
}

// (0x4f6b0a)
void BattleVoices::tellBonuses(float seconds, int team) {
    if (_toBonuses <= 0 || (_toBonuses -= seconds) > 0)
        return;
    for (const int owner : {1, 2})
        for (size_t bit = 0; bit < kBonusBits; ++bit) {
            const std::string &voice = _conquest.team(team).setup->bonusVoices[size_t(owner)][bit];
            if ((_conquest.team(owner).setup->bonuses >> bit & 1) != 0 && !voice.empty())
                _sounds.playInTurn(voice);
        }
}

void BattleVoices::update(float seconds, int team, int player, const std::vector<ConquestEvent> &news) {
    chooseMusic(team);
    tellBonuses(seconds, team);
    const TeamSetup &own = *_conquest.team(team).setup;
    for (size_t i = 1; i < kTeams && _conquest.winner() == 0; ++i) {
        const Team &each = _conquest.team(int(i));
        _bleeding[i] = std::max(0.0f, _bleeding[i] - seconds);
        if (each.bleedRate > 0 && _bleeding[i] <= 0 && !own.bleedingVoices[i].empty()) {
            _sounds.playInTurn(own.bleedingVoices[i]);
            _bleeding[i] = kBleedingEach;
        }
        if (!_toldLow[i] && !own.lowVoices[i].sound.empty() && isReached(own.lowVoices[i], each)) {
            _sounds.playInTurn(own.lowVoices[i].sound);
            _toldLow[i] = true;
        }
    }
    for (const ConquestEvent &event : news) {
        tellPost(event, team);
        if (event.kind == ConquestEvent::Kind::kOutside && event.character == player && !own.outOfBoundsVoice.empty())
            _sounds.playInTurn(own.outOfBoundsVoice);
    }
    playPosts();
    _musicPlayer.update(seconds);
}

} // namespace reluva::zero::swbf
