// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/mission_sounds.h"

#include "audio/imuse.h"
#include "common/log.h"
#include "common/text.h"
#include "engines/jedi/formats/sound.h"
#include "engines/jedi/game/sound_levels.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <string_view>
#include <utility>

namespace reluva::jedi {

namespace {

// Up to where a sound is as loud as can be, and from where it isn't heard.
constexpr Fixed kNear = 30 * kOne;
constexpr Fixed kFar = 150 * kOne;

constexpr int kHalfTurn = 0x2000;
constexpr int kAngles = 0x3fff;
constexpr int kPanStep = 0x200;
constexpr int kPanPerStep = 6;

/** The volume a sound is played at, at the most: a few are given less than the others (0x32165, 0x3bed2...). */
int volumeOf(std::string_view name) {
    static constexpr std::pair<std::string_view, int> kQuieter[] = {
        {"remote-2.voc", 40}, {"phase1c.voc", 100}, {"phase2c.voc", 100}, {"phase3c.voc", 120}};
    const std::string lower = text::toLower(name);
    const auto found = std::ranges::find(kQuieter, lower, &std::pair<std::string_view, int>::first);
    return found == std::end(kQuieter) ? audio::kImuseMaxVolume : found->second;
}

} // namespace

MissionSounds::~MissionSounds() {
    for (const auto &[number, playing] : _playing)
        _mixer->stop(playing.handle);
}

void MissionSounds::setVolume(int volume) {
    _allVolume = volume;
    for (const auto &[number, playing] : _playing)
        send(playing);
}

void MissionSounds::pause(bool on) {
    for (const auto &[number, playing] : _playing)
        _mixer->setPaused(playing.handle, on);
}

int MissionSounds::play(const std::string &name, bool loops) {
    Playing playing;
    playing.levels = {volumeOf(name), kMiddlePan};
    return start(name, playing, loops);
}

int MissionSounds::playAt(const std::string &name, const Vector3 &place, bool loops) {
    Playing playing;
    playing.place = place;
    playing.most = volumeOf(name);
    playing.follows = loops;
    playing.levels = levelsOf(playing);
    return start(name, playing, loops);
}

void MissionSounds::stop(int number) {
    const auto playing = _playing.find(number);
    if (playing == _playing.end())
        return;
    _mixer->stop(playing->second.handle);
    _playing.erase(playing);
}

void MissionSounds::move(int number, const Vector3 &place, Fixed part) {
    const auto playing = _playing.find(number);
    if (playing == _playing.end())
        return;
    playing->second.place = place;
    playing->second.part = part;
    playing->second.levels = levelsOf(playing->second);
    send(playing->second);
}

void MissionSounds::listenFrom(const Camera &ears) {
    _ears = ears;
    std::erase_if(_playing, [this](const auto &p) { return !_mixer->isPlaying(p.second.handle); });
    for (auto &[number, playing] : _playing)
        if (playing.follows) {
            playing.levels = levelsOf(playing);
            send(playing);
        }
}

int MissionSounds::start(const std::string &name, Playing playing, bool loops) {
    if (!_mixer)
        return 0;
    const auto sound = read(name);
    if (!sound)
        return 0;
    playing.handle = _mixer->play(sound, audio::SoundType::kEffects, 0, 0, loops || sound->loopEnd > 0);
    send(playing);
    _playing.emplace(++_last, playing);
    return _last;
}

std::shared_ptr<const audio::Sound> MissionSounds::read(const std::string &name) {
    const auto [at, isNew] = _sounds.try_emplace(name);
    if (!isNew)
        return at->second;
    std::vector<uint8_t> data;
    auto sound = std::make_shared<audio::Sound>();
    Error err = _files.read(name, data);
    if (!err)
        err = parseSound(data, *sound);
    if (err)
        log::warning("%s: %s", name.c_str(), err.message.c_str());
    else if (!sound->samples.empty())
        at->second = std::move(sound);
    return at->second;
}

// 0x23f9a
MissionSounds::Levels MissionSounds::levelsOf(const Playing &playing) const {
    const Vector3 away = playing.place - _ears.place;
    const Fixed distance = add(std::abs(away.y), roughDistance(away.x, away.z));
    Levels levels;
    if (distance < kNear)
        levels.volume = playing.most;
    else if (distance < kFar)
        levels.volume = multiply(divide(kFar - distance, kFar - kNear), playing.most);
    levels.volume = multiply(playing.part, levels.volume);
    // From 0 ahead to the most at a quarter of a turn, and to 0 again behind.
    const int fromBehind = (angleOf(away.x, away.z) - _ears.yaw + kHalfTurn) & kAngles;
    const int step = fromBehind / kPanStep - kHalfTurn / kPanStep;
    const int aside = std::min(std::abs(step), kHalfTurn / kPanStep - std::abs(step)) * kPanPerStep;
    levels.pan = kMiddlePan + (step < 0 ? -aside : aside);
    return levels;
}

void MissionSounds::send(const Playing &playing) {
    setLevels(*_mixer, playing.handle, _allVolume, playing.levels.volume, playing.levels.pan);
}

} // namespace reluva::jedi
