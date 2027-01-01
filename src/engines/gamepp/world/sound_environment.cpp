// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/world/sound_environment.h"

#include "common/random.h"
#include "engines/gamepp/script/angles.h"

#include <algorithm>
#include <cmath>

namespace reluva::gamepp {

namespace {

constexpr size_t kMostAlike = 8; // for one thing at one distance (0x69b8f0)
constexpr size_t kMostAsked = 256;
constexpr size_t kMostEffects = 8; // a frame (0x69c200)

} // namespace

void SoundEnvironment::add(Kind kind, const Sound &sound) {
    Sound s = sound;
    s.priority = std::clamp(s.priority, 0, int32_t(kPriorities) - 1);
    std::vector<std::vector<Sound>> &all = _kinds[size_t(kind)].sounds[{s.situation, s.whose}];
    auto at = all.begin();
    while (at != all.end() && at->front().near < s.near)
        ++at;
    if (at == all.end() || at->front().near != s.near) {
        all.insert(at, {s});
        return;
    }
    if (at->size() >= kMostAlike)
        return;
    // The last one's priority and distance are all of theirs.
    for (Sound &other : *at) {
        other.priority = s.priority;
        other.far = s.far;
    }
    at->push_back(s);
}

bool SoundEnvironment::hear(const Sound &sound, const Model::Vec3 &place, Playing &out) const {
    if (sound.near == sound.far)
        return true;
    const float x = place[0] - _camera[0];
    const float y = place[1] - _camera[1];
    const float z = place[2] - _camera[2];
    const float square = x * x + y * y + z * z;
    if (sound.near * sound.near > square || sound.far * sound.far < square)
        return false;
    out.volume = (sound.far - std::sqrt(square)) / (sound.far - sound.near);
    const float across = std::sqrt(x * x + z * z);
    if (across > 0)
        out.pan = (x * cosineOf(_yaw) - z * sineOf(_yaw)) / across;
    return true;
}

void SoundEnvironment::play(Kind kind, int32_t situation, int32_t whose, const Model::Vec3 &place, uint32_t delay,
                            std::mt19937 &generator) {
    Sounds &of = _kinds[size_t(kind)];
    const auto it = of.sounds.find({situation, whose});
    size_t waiting = 0;
    for (const auto &a : of.asked)
        waiting += a.size();
    if (it == of.sounds.end() || waiting >= kMostAsked)
        return;
    for (const std::vector<Sound> &alike : it->second) {
        Playing p;
        if (!hear(alike.front(), place, p))
            continue;
        const Sound &s = alike[random::below(generator, uint32_t(alike.size()))];
        p.file = s.file;
        p.situation = situation;
        p.whose = whose;
        p.volume *= s.volume;
        p.delay = delay;
        of.asked[size_t(s.priority)].push_back(std::move(p));
        return;
    }
}

std::optional<SoundEnvironment::Playing> SoundEnvironment::next(Sounds &of, bool firstToo) {
    for (size_t i = firstToo ? 0 : 1; i < of.asked.size(); ++i) {
        std::vector<Playing> &asked = of.asked[i];
        if (asked.empty())
            continue;
        const auto at = i == 0 ? asked.begin() : asked.end() - 1;
        Playing p = std::move(*at);
        asked.erase(at);
        return p;
    }
    return std::nullopt;
}

void SoundEnvironment::dropUnplayed(Sounds &of) {
    for (size_t i = 1; i < of.asked.size(); ++i)
        of.asked[i].clear();
}

std::vector<SoundEnvironment::Playing> SoundEnvironment::effects() {
    Sounds &of = _kinds[size_t(Kind::kEffects)];
    std::vector<Playing> out;
    while (out.size() < kMostEffects) {
        std::optional<Playing> p = next(of, out.empty());
        if (!p)
            break;
        out.push_back(std::move(*p));
    }
    dropUnplayed(of);
    return out;
}

void SoundEnvironment::speak(uint64_t frame, const std::function<uint32_t(const Playing &)> &start) {
    Sounds &of = _kinds[size_t(Kind::kSpeech)];
    if (_speaking && frame >= _until)
        _speaking.reset();
    for (bool first = true; !_speaking; first = false) {
        std::optional<Playing> p = next(of, first);
        if (!p)
            break;
        if (const uint32_t frames = start(*p)) {
            _until = frame + frames + p->delay;
            _speaking = std::move(p);
        }
    }
    dropUnplayed(of);
}

float SoundEnvironment::loudnessAt(const Model::Vec3 &place, float far) {
    const float away = std::sqrt(place[0] * place[0] + place[1] * place[1] + place[2] * place[2]);
    return away < far ? (far - away) / far : 0;
}

void SoundEnvironment::stopSpeech(bool waiting) {
    _speaking.reset();
    if (waiting)
        for (auto &asked : _kinds[size_t(Kind::kSpeech)].asked)
            asked.clear();
}

} // namespace reluva::gamepp
