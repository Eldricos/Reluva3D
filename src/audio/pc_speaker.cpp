// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/pc_speaker.h"

#include <algorithm>

namespace reluva::audio {

void PcSpeaker::play(uint16_t divisor) {
    constexpr uint32_t kLongest = 65536;
    // 2 is the least the timer allows.
    _on = divisor != 1;
    _divisor = divisor ? divisor : kLongest;
    _high = false;
    _left = 0;
}

// Each sample is the mean of the wave over its time, which keeps its
// highest overtones from coming back as false low notes.
void PcSpeaker::render(int16_t *out, int frames, int rate) {
    // Half as high as the SN76496's loudest tone, so that music written for either is about as loud.
    constexpr int64_t kHeight = 4096;
    if (!_on) {
        std::fill(out, out + frames, int16_t(0));
        return;
    }
    for (int i = 0; i < frames; ++i) {
        int64_t sum = 0;
        for (uint64_t left = kClock; left > 0;) {
            if (_left == 0) {
                // The high half of an odd wave is the longer, by a tick.
                _high = !_high;
                _left = uint64_t(_high ? (_divisor + 1) / 2 : _divisor / 2) * uint64_t(rate);
            }
            const uint64_t part = std::min(left, _left);
            sum += int64_t(part) * (_high ? kHeight : -kHeight);
            left -= part;
            _left -= part;
        }
        out[i] = int16_t(sum / int64_t(kClock));
    }
}

} // namespace reluva::audio
