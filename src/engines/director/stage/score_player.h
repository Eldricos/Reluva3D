// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/director/formats/movie.h"
#include "engines/director/formats/transition.h"
#include "engines/director/stage/film.h"
#include "engines/director/stage/painter.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::director {

/**
 * Plays a movie's score on its stage, without the scripts
 * (docs/engines/director/systems/stage.md). The caller has the clock, in
 * milliseconds, and calls goOn() often.
 */
class ScorePlayer {
public:
    /** Opens a movie with the casts it links. Its films are looked for in `films`. */
    Error open(const std::filesystem::path &movie, const std::filesystem::path &films);
    /** Plays on this mixer, which has to outlive the player; null for silence. Before start(). */
    void setMixer(audio::Mixer *mixer) { _mixer = mixer; }

    /** Enters frame 1. */
    void start(uint64_t now);
    /** Goes on to a time. */
    void goOn(uint64_t now);
    /** Stops its sounds and films, for good: before its mixer goes. */
    void stop();
    /** What the next frame is, in place of the one that follows. */
    void goTo(int frame) { _next = frame; }

    const Movie &movie() const { return _movie; }
    /** The frame it is in, from 1; and how many it has entered, one gone to again among them. */
    ///@{
    int frame() const { return _frame; }
    uint64_t entered() const { return _entered; }
    ///@}
    /** Whether the last frame is over. It stays on the stage. */
    bool ended() const { return _ended; }
    /** The frame of a label, in any case; nothing if there's none. */
    std::optional<int> labelled(const std::string &label) const;

    /** The stage, kRGBA32. It changes only as goOn() does. */
    const Surface &screen() const { return _screen; }
    /** What it couldn't do since the last call, each thing once. */
    std::vector<std::string> takeReports();

private:
    // A channel of the score as it goes on from frame to frame.
    struct Channel {
        MemberRef what;
        std::unique_ptr<Film> film;
        size_t loopFrame = 0;
    };
    struct SoundChannel {
        MemberRef what;
        audio::SoundHandle playing = audio::kNoSound;
        uint64_t ends = 0;
    };

    const Frame &current() const { return _movie.score().frames()[size_t(_frame) - 1]; }
    void enter(int frame, uint64_t now);
    void enterChannels(uint64_t now);
    void enterSounds(uint64_t now);
    void beginTransition();
    void draw();
    bool isOver(uint64_t now) const;
    void report(const std::string &text);

    Movie _movie;
    std::filesystem::path _films;
    std::unique_ptr<Painter> _painter;
    audio::Mixer *_mixer = nullptr;
    std::vector<Channel> _channels;
    SoundChannel _sounds[2];

    int _frame = 0;
    int _next = 0; // 0 for the one that follows
    uint64_t _entered = 0;
    uint64_t _enteredAt = 0;
    int _tempo = 0;
    bool _ended = false;

    Surface _stage;  // the frame, all of it
    Surface _before; // what a transition began with
    Surface _screen;
    Transition _transition; // of no milliseconds when there's none
    int _step = 0;

    std::set<std::string> _reported;
    std::vector<std::string> _reports;
};

} // namespace reluva::director
