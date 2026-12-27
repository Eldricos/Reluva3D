// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A film played as the game plays its Bink films: on the whole window, its
// sound through the mixer, which clocks its frames (systems/menus.md).

#include "audio/mixer.h"
#include "common/types.h"
#include "image/image.h"
#include "video/bink.h"

#include <cstdint>
#include <vector>

namespace reluva::odyssey {

/** One film playing. */
class FilmPlayer {
public:
    /**
     * Starts a film from its file's bytes, its sound in `mixer` (which may
     * be null, the system's clock then timing it).
     * @return An error if it isn't a film that decodes.
     */
    Error start(std::vector<uint8_t> bytes, audio::Mixer *mixer, uint64_t nowMs);
    /** Stops it and its sound. */
    void stop();
    /** Whether it has ended, or was stopped. */
    bool ended() const { return _ended; }

    /** Decodes the frames due by `nowMs`. */
    void update(uint64_t nowMs);
    /**
     * Draws the last frame on `target`, an RGBA32 surface the window's
     * size, scaled to fit its width or height, black around it.
     */
    void draw(Surface &target) const;

private:
    double clock(uint64_t nowMs) const;

    bink::Movie _movie;
    image::Image _frame;
    audio::Mixer *_mixer = nullptr;
    audio::SoundHandle _sound = audio::kNoSound;
    double _rate = 0;
    uint64_t _startMs = 0;
    bool _ended = true;
};

} // namespace reluva::odyssey
