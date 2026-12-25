// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/steps.h"

#include "audio/pc_speaker.h"

namespace reluva::wof {

uint64_t msToTicks(uint64_t ms) {
    return ms * audio::PCSpeaker::kClock / (uint64_t(kTickCounts) * 1000);
}

uint64_t ticksToMs(uint64_t ticks) {
    const uint64_t counts = ticks * kTickCounts * 1000;
    return (counts + audio::PCSpeaker::kClock - 1) / audio::PCSpeaker::kClock;
}

void StepPlayer::start(Steps steps, uint64_t at, std::function<bool()> isCut) {
    _steps = std::move(steps);
    _isCut = std::move(isCut);
    _cut = false;
    _next = 0;
    _at = at;
}

void StepPlayer::update(uint64_t now) {
    while (playing() && now >= _at) {
        _cut = _next && _steps[_next - 1].mayEnd && _isCut && _isCut();
        if (_cut || _next == _steps.size())
            return stop();
        const Step &step = _steps[_next++];
        step.draw();
        if (step.sound && _play)
            _play(*step.sound);
        _at += uint64_t(step.ticks);
    }
}

} // namespace reluva::wof
