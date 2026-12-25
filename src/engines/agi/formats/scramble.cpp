// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/agi/formats/scramble.h"

#include <cstddef>
#include <string_view>

namespace reluva::agi {

void scramble(std::span<uint8_t> data) {
    // The bytes are XORed with it over and over (0x7ab; it's at 0x8e9 in agidata.ovl).
    constexpr std::string_view kKey = "Avis Durgan";
    for (size_t i = 0; i < data.size(); ++i)
        data[i] = uint8_t(data[i] ^ uint8_t(kKey[i % kKey.size()]));
}

} // namespace reluva::agi
