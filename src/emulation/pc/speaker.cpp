// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/speaker.h"

#include <algorithm>

namespace reluva::pc {

namespace {

// The cone pushed all the way out: a quarter of full scale *(guessed)*,
// below the sound card's loudest, as a speaker heard beside it is.
constexpr int32_t kFull = 8192;
// The filter that takes out a level held, as the speaker's coupling does,
// so a speaker left on is silent: y = x - x' + 0.995 y' *(guessed)*.
constexpr int32_t kKeep = 65209; // 0.995 in 16 bits

} // namespace

Speaker::Speaker(Scheduler &scheduler, Pit &pit) : _scheduler(scheduler), _pit(pit) {
    _pit.beforeSpeaker = [this] { advance(); };
}

Speaker::~Speaker() {
    _pit.beforeSpeaker = nullptr;
}

void Speaker::advance() {
    const uint64_t due = _scheduler.now() * kRate / kClockRate;
    for (; _frames < due; ++_frames) {
        // In the master clock's cycles, the timer's clocks at either end
        // counted for the part of them in the frame: a tone of a few clocks
        // a period is then its average, with no ripple from where frames
        // fall.
        const uint64_t from = _frames * kClockRate / kRate;
        const uint64_t to = (_frames + 1) * kClockRate / kRate;
        const uint64_t first = from / Pit::kDivisor;
        const uint64_t last = (to - 1) / Pit::kDivisor;
        uint64_t high = 0;
        if (first == last) {
            high = _pit.speakerHigh(first, first + 1) * (to - from);
        } else {
            high = _pit.speakerHigh(first, first + 1) * ((first + 1) * Pit::kDivisor - from) +
                   _pit.speakerHigh(first + 1, last) * Pit::kDivisor +
                   _pit.speakerHigh(last, last + 1) * (to - last * Pit::kDivisor);
        }
        const auto in = int32_t(high * kFull / (to - from));
        // Rounded toward 0, so a level left alone falls all the way.
        const int32_t out = in - _lastIn + int32_t(int64_t(_lastOut) * kKeep / 65536);
        _lastIn = in;
        _lastOut = out;
        _made.push_back(int16_t(std::clamp(out, -32768, 32767)));
    }
}

void Speaker::produce(std::vector<int16_t> &out) {
    advance();
    out.insert(out.end(), _made.begin(), _made.end());
    _made.clear();
}

void Speaker::sync(SavedState &s) {
    s.part("speaker");
    s.io(_frames);
    s.io(_lastIn);
    s.io(_lastOut);
    s.io(_made);
}

} // namespace reluva::pc
