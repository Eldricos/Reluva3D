// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::audio {

/** The bytes and the samples of one packet of Apple's IMA ADPCM, which is one channel's. */
///@{
constexpr size_t kIma4PacketBytes = 34;
constexpr size_t kIma4PacketSamples = 64;
///@}

/**
 * Decodes Apple's IMA ADPCM ('ima4'), of QuickTime movies and AIFF-C files
 * (docs/common/audio/ima4.md): packets of 64 samples, the channels' in
 * turn. Adds the samples to `out`, interleaved; a packet cut short is left out.
 */
void decodeIma4(const uint8_t *data, size_t size, int channels, std::vector<int16_t> &out);

} // namespace reluva::audio
