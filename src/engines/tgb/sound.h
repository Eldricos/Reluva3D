// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/script/machine.h"

#include <array>
#include <cstdint>
#include <string>

namespace reluva::tgb {

/** The sounds as the scripts have them: their profiles, and the channels' volumes. Nothing is heard yet. */
class SoundBoard {
public:
    explicit SoundBoard(Machine &machine);

    /** Starts a sound by its profile's name, and gives its number; 0 if there's no such profile. */
    int32_t play(const std::string &profile);

private:
    static constexpr size_t kChannels = 32;

    Machine &_machine;
    int32_t _last = 0;
    std::array<float, kChannels> _volumes = {};
};

} // namespace reluva::tgb
