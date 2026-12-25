// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/sound.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

namespace reluva::testdrive {

namespace {

// The driving writes these to the end of the notes' table itself (DS:0x64fc).
constexpr int kEngineNote = 85;
constexpr int kTyreNote = 86;
constexpr int kBeepNote = 87;

TuneStep noteFor(int note, int ticks) {
    return {.note = note, .ticks = ticks};
}

constexpr TuneStep kNoGaps = {.kind = TuneStep::Kind::kGap};

// By the table at DS:0x2077: a wave for every 32 revs a minute, by the
// timer chip's clock as the original has it, a little short.
uint16_t engineDivisor(int revs) {
    constexpr int kClock = 1193180;
    constexpr int kRevsPerNote = 64;
    constexpr int kLowest = 0xffff;
    const int waves = 2 * std::max(revs / kRevsPerNote, 1);
    return uint16_t(std::min((kClock + waves / 2) / waves, kLowest));
}

uint16_t tyreDivisor(TyreNoise noise) {
    switch (noise) {
    case TyreNoise::kSpinning:
        return 0x474; // 0x426d
    case TyreNoise::kSkidding:
        return 0x8e8; // 0x40a7
    case TyreNoise::kNone:
        break;
    }
    return 0xffff; // which is as good as silent: 18 waves a second (0x4017)
}

} // namespace

// The drive's two are at DS:0xb05 and DS:0xb0f.
Sound::Sound(const GameData &data)
    : _data(data), _driving{"driving", {kNoGaps, noteFor(kEngineNote, 3), noteFor(kTyreNote, 1)}},
      _beep{"beep", {kNoGaps, noteFor(kBeepNote, 1)}}, _player(data.program.noteDivisors) {
    constexpr uint16_t kBeep = 900; // DS:0x6500
    _player.setNote(kBeepNote, kBeep);
}

void Sound::playTune(Screen screen) {
    constexpr std::array<std::string_view, 4> kNames = {"sng2", "sng4", "sng3", "sng1"}; // DS:0x4f
    const auto found = std::ranges::find(_data.tunes, kNames[size_t(screen)], &Tune::name);
    if (found != _data.tunes.end())
        _player.play(*found);
}

void Sound::startDriving(const DrivingState &state) {
    follow(state);
    _player.playBehind(_driving);
}

void Sound::follow(const DrivingState &state) {
    _player.setNote(kEngineNote, engineDivisor(state.noteRevs));
    _player.setNote(kTyreNote, tyreDivisor(state.noise));
}

audio::SpeakerTone Sound::tick() {
    if (_isPaused)
        _player.mute();
    else
        _player.tick();
    return _player.tone();
}

} // namespace reluva::testdrive
