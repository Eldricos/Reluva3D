// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/formats/sounds.h"

#include "audio/interplay_acm.h"
#include "common/bytes.h"

#include <algorithm>

namespace reluva::stacademy {

Error decodeGameSound(const uint8_t *data, size_t size, audio::Sound &out) {
    out = {};
    constexpr size_t kHeader = 8;
    if (size < kHeader || readBE32(data) != tagBE('S', 'F', 'A', 'D'))
        return audio::decodeInterplayAcm(data, size, out);
    const size_t plain = readBE32(data + 4);
    if (plain > size - kHeader)
        return Error::fail("a sound cut short");
    if (Error e = audio::decodeInterplayAcm(data + kHeader + plain, size - kHeader - plain, out))
        return e;
    // The start is played as it was before packing (0x401320).
    const size_t samples = std::min(plain / 2, out.samples.size());
    for (size_t i = 0; i < samples; ++i)
        out.samples[i] = int16_t(readLE16(data + kHeader + i * 2));
    return Error::success();
}

} // namespace reluva::stacademy
