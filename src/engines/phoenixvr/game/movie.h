// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A 4X movie played over the game, as `SH_Play_Movie` plays one. See
// docs/engines/phoenixvr/games/shmummy/systems/movies.md.

#include "audio/mixer.h"
#include "audio/stream.h"
#include "common/types.h"
#include "video/fourxm.h"

#include <filesystem>
#include <memory>

namespace reluva::phoenixvr {

/**
 * A movie playing (0x43c650): its frames decoded as their time comes, by
 * the clock, its sound queued as it's decoded, the picture in the middle
 * of the screen on black.
 */
class Movie {
public:
    Movie() = default;
    Movie(const Movie &) = delete;
    Movie &operator=(const Movie &) = delete;
    ~Movie() { stop(); }

    /** Reads the movie and decodes its first frame, `track` its sound's (0x43c791). */
    Error open(const std::filesystem::path &file, int track = 0);

    /** Starts its sound on `mixer`; with none it plays silent. */
    void start(audio::Mixer *mixer);

    /**
     * Decodes the frames due `seconds` after the start, each built on the
     * one before. False once the last frame is on and its sound has played.
     */
    bool step(double seconds);

    /** Draws the frame on, in the middle of `out`, the rest black. */
    void draw(Surface &out) const;

    /** Stops its sound. */
    void stop();

    /** The movie's file, read. */
    const fourxm::Decoder &decoder() const { return _decoder; }

private:
    fourxm::Decoder _decoder;
    Surface _frame;
    audio::Mixer *_mixer = nullptr;
    std::shared_ptr<audio::QueuingStream> _sound;
    audio::SoundHandle _handle = audio::kNoSound;
};

} // namespace reluva::phoenixvr
