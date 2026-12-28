// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/ima4.h"

#include "audio/ima.h"
#include "common/bytes.h"

#include <cstdlib>

namespace reluva::audio {

void decodeIma4(const uint8_t *data, size_t size, int channels, std::vector<int16_t> &out) {
    const size_t step = size_t(channels);
    const size_t packets = size / (kIma4PacketBytes * step);
    const size_t start = out.size();
    out.resize(start + packets * kIma4PacketSamples * step);
    std::vector<ImaChannel> running(step);
    for (size_t p = 0; p < packets; ++p) {
        for (size_t c = 0; c < step; ++c) {
            const uint8_t *packet = data + (p * step + c) * kIma4PacketBytes;
            // The first sample's top 9 bits, then the step index in 7.
            const uint16_t head = readBE16(packet);
            const int sample = int16_t(head & 0xff80);
            const int index = head & 0x7f;
            ImaChannel &channel = running[c];
            // A header that only repeats what the last packet left, less exactly, is passed over
            // (QuickTime 4.0.3's QuickTime.qts, 0x669160e0).
            if (index != channel.index || std::abs(sample - channel.sample) > 0x7f)
                channel = {sample, std::min(index, 88)};
            int16_t *to = &out[start + p * kIma4PacketSamples * step + c];
            for (size_t i = 0; i < kIma4PacketSamples; ++i, to += step) {
                const unsigned pair = packet[2 + i / 2];
                *to = channel.decode(i & 1 ? pair >> 4 : pair & 15);
            }
        }
    }
}

} // namespace reluva::audio
