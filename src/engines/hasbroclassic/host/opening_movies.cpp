// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/host/opening_movies.h"

#include <cstdint>
#include <initializer_list>
#include <utility>

namespace reluva::hasbroclassic {

bool skipOpeningMovies(x86::Cpu &cpu) {
    constexpr uint32_t kFrame = 0x68ec8b55; // push ebp; mov ebp, esp; then a push of the file's name
    constexpr uint8_t kReturn = 0xc3;
    const auto players = {std::pair{0x5625bfu, 0x5b0134u}, std::pair{0x5625eeu, 0x5b0160u}};
    for (const auto &[code, name] : players)
        if (cpu.read32(code) != kFrame || cpu.read32(code + 4) != name)
            return false;
    for (const auto &[code, name] : players)
        cpu.write8(code, kReturn);
    return true;
}

} // namespace reluva::hasbroclassic
