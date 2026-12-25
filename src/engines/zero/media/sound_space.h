// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/media/sound_settings.h"
#include "graphics/gfx3d.h"

#include <optional>

namespace reluva::zero {

/** Who hears: usually the camera. */
struct SoundListener {
    gfx::Vec3 position{};
    gfx::Vec3 right{1, 0, 0}; ///< A unit vector.
    gfx::Vec3 velocity{};     ///< Metres a second.
};

/** Where a sound is. */
struct SoundPlace {
    gfx::Vec3 position{};
    gfx::Vec3 velocity{}; ///< Metres a second.
    /** Distances that replace the sound's own. */
    ///@{
    std::optional<float> minimum;
    std::optional<float> maximum;
    std::optional<float> mute;
    ///@}

    /** A sound's distances with these in place of its own. */
    SoundRange rangeOf(SoundRange range) const;
};

/** How loud a sound is so many metres away, 0 to 1. */
float gainAt(const SoundRange &range, float distance);

/** How loud each of two loudspeakers plays something, 0 to 1. */
struct SpeakerGains {
    float left = 1;
    float right = 1;
};
/** For something with a place: half each in front, behind or here. */
SpeakerGains speakersFor(const SoundListener &listener, const gfx::Vec3 &position);
/** For something without: `pan` from -1 (left) to 1 takes from the other side. */
SpeakerGains speakersFor(float pan);

/** What moving to or from the listener does to a sound's pitch, a factor. */
float dopplerOf(const SoundListener &listener, const SoundPlace &place);

} // namespace reluva::zero
