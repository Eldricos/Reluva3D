// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/noid/formats/speaker_sounds.h"

#include "common/bytes.h"

namespace reluva::noid {

Error readSpeakerSounds(std::span<const uint8_t> data, std::vector<SpeakerSound> &out) {
    out.clear();
    for (size_t at = 0; at < data.size();) {
        if (data.size() - at < 2)
            return Error::fail("cut short");
        const size_t size = readLE16(&data[at]);
        at += 2;
        if (data.size() - at < size)
            return Error::fail("cut short");
        const auto bits = data.subspan(at, size);
        out.emplace_back(bits.begin(), bits.end());
        at += size;
    }
    return Error::success();
}

} // namespace reluva::noid
