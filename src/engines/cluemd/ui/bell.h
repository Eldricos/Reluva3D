// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/system.h"

#include <map>
#include <memory>
#include <string>

namespace reluva::cluemd {

/**
 * The computer's bell, the only sound the game makes
 * (docs/engines/cluemd/systems/interface.md). Silent if there's no sound output.
 */
class Bell {
public:
    /** `system` has to outlive it; `settings` are GameTarget's. */
    Bell(System &system, const std::map<std::string, std::string> &settings);
    ~Bell();
    Bell(const Bell &) = delete;
    Bell &operator=(const Bell &) = delete;

    /** Rings it, from the start if it's still ringing. */
    void ring();

private:
    System &_system;
    audio::Mixer _mixer;
    std::shared_ptr<const audio::Sound> _sound;
    bool _heard = false;
};

} // namespace reluva::cluemd
