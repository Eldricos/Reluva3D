// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/recording.h"

#include "common/bytes.h"

#include <bit>
#include <cmath>

namespace reluva::factor5 {

Error parseRecording(std::span<const uint8_t> data, std::vector<RecordedFrame> &out) {
    out.clear();
    if (data.empty() || data.size() % kRecordedFrameSize != 0)
        return Error::fail("Not a recorded flight");
    for (size_t at = 0; at < data.size(); at += kRecordedFrameSize) {
        const uint8_t *p = &data[at];
        const RecordedFrame frame{std::bit_cast<float>(readBE32(p)), readBE16(p + 4), int8_t(p[6]), int8_t(p[7])};
        if (!std::isfinite(frame.seconds) || frame.seconds < 0)
            return Error::fail("The recorded flight is damaged");
        out.push_back(frame);
    }
    return Error::success();
}

} // namespace reluva::factor5
