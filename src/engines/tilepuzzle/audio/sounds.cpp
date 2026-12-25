// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/audio/sounds.h"

#include "engines/tilepuzzle/game/world.h"

#include <initializer_list>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

constexpr int kRate = 22050;
constexpr int kLoudness = 5000; // of 32767: a square wave is loud for its height

struct Note {
    int hz; // kRest for silence, kNoise for a hiss
    int ms;
};
constexpr int kRest = 0;
constexpr int kNoise = -1;

std::shared_ptr<const audio::Sound> made(std::initializer_list<Note> notes) {
    auto sound = std::make_shared<audio::Sound>();
    sound->rate = kRate;
    sound->channels = 1;
    uint32_t noise = 1;
    for (const Note &n : notes)
        for (int i = 0; i < n.ms * kRate / 1000; ++i) {
            bool high = i * 2 * n.hz / kRate % 2 == 0;
            if (n.hz == kNoise) {
                if (i % 4 == 0) // a lower hiss than a new level each sample
                    noise = noise >> 1 ^ (noise & 1 ? 0xb400u : 0u);
                high = (noise & 1) != 0;
            }
            sound->samples.push_back(n.hz == kRest ? int16_t(0) : int16_t(high ? kLoudness : -kLoudness));
        }
    return sound;
}

} // namespace

Sounds::Sounds(System &sys, int volume) : _sys(sys), _mixer(sys.audioRate()) {
    const auto set = [this](Effect e, std::initializer_list<Note> notes) { _effects[size_t(e)] = made(notes); };
    set(Effect::kDied, {{440, 60}, {392, 60}, {330, 60}, {262, 80}, {196, 100}, {131, 200}});
    set(Effect::kWon, {{523, 90}, {659, 90}, {784, 90}, {1047, 160}, {784, 80}, {1047, 260}});
    set(Effect::kExit, {{988, 60}, {1319, 60}, {1568, 60}, {1976, 120}});
    set(Effect::kSplash, {{kNoise, 90}, {180, 20}, {140, 20}, {110, 30}});
    set(Effect::kDoor, {{196, 40}, {kRest, 20}, {262, 40}, {330, 60}});
    set(Effect::kGates, {{110, 30}, {98, 30}, {110, 30}, {82, 60}});
    set(Effect::kGem, {{1319, 40}, {1760, 70}});
    set(Effect::kKey, {{880, 40}, {1109, 40}, {1319, 60}});
    set(Effect::kSpit, {{kNoise, 40}, {600, 15}, {400, 15}});
    set(Effect::kPush, {{70, 25}, {60, 25}});
    set(Effect::kTeleport, {{330, 20}, {494, 20}, {740, 20}, {1109, 20}, {1661, 40}});
    set(Effect::kCrumble, {{kNoise, 30}, {90, 20}, {kNoise, 30}, {65, 40}});
    set(Effect::kFuse, {{1800, 10}, {kNoise, 120}});
    set(Effect::kBlast, {{60, 20}, {kNoise, 180}, {50, 30}, {kNoise, 90}, {40, 60}});
    set(Effect::kTick, {{660, 12}});
    set(Effect::kRewind, {{784, 12}, {587, 12}, {440, 12}, {330, 16}});
    _mixer.setMasterVolume(volume);
    (void)audio::startMixerOutput(_sys, _mixer); // without sound, the game still plays
}

Sounds::~Sounds() {
    _sys.stopAudio();
}

void Sounds::play(Effect effect) {
    // One voice, as the speaker had: a new sound cuts the last one short.
    _mixer.stop(_playing);
    _playing = _mixer.play(_effects[size_t(effect)], audio::SoundType::kEffects);
}

void Sounds::tick() {
    play(Effect::kTick);
}

void Sounds::rewind() {
    play(Effect::kRewind);
}

void Sounds::play(uint32_t happened) {
    constexpr std::pair<uint32_t, Effect> kFor[] = {
        {happening::kDied, Effect::kDied},         {happening::kWon, Effect::kWon},
        {happening::kBlast, Effect::kBlast},       {happening::kExitOpened, Effect::kExit},
        {happening::kTeleport, Effect::kTeleport}, {happening::kSplash, Effect::kSplash},
        {happening::kFuse, Effect::kFuse},         {happening::kDoor, Effect::kDoor},
        {happening::kGates, Effect::kGates},       {happening::kGem, Effect::kGem},
        {happening::kKey, Effect::kKey},           {happening::kCrumble, Effect::kCrumble},
        {happening::kSpit, Effect::kSpit},         {happening::kPush, Effect::kPush},
    };
    for (const auto &[bit, effect] : kFor)
        if (happened & bit)
            return play(effect);
}

} // namespace reluva::tilepuzzle
