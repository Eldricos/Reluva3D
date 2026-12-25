// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/steps.h"

#include "audio/pc_speaker.h"

namespace reluva::wof {

uint64_t ticksToMs(uint64_t ticks) {
    const uint64_t counts = ticks * kTickCounts * 1000;
    return (counts + audio::PCSpeaker::kClock - 1) / audio::PCSpeaker::kClock;
}

void StepPlayer::start(Steps steps, uint64_t nowMs) {
    _steps = std::move(steps);
    _next = 0;
    _startMs = nowMs;
    _ticks = 0;
    update(nowMs);
}

bool StepPlayer::update(uint64_t nowMs) {
    bool drawn = false;
    while (playing() && nowMs >= _startMs + ticksToMs(_ticks)) {
        if (_next == _steps.size()) {
            stop();
            break;
        }
        const Step &step = _steps[_next++];
        step.draw();
        if (step.sound && _play)
            _play(*step.sound);
        _ticks += uint64_t(step.ticks);
        drawn = true;
    }
    return drawn;
}

} // namespace reluva::wof
