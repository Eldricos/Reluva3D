// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/events.h"
#include "common/system.h"
#include "common/types.h"
#include "engines/newworlds/game_files.h"
#include "video/bink.h"

#include <cstdint>
#include <deque>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::newworlds {

// The game's movies (Bink): played over the whole screen with their sound,
// one after another, until they end or are skipped (docs/engines/newworlds/formats/media.md#movies).
class MoviePlayer {
public:
    MoviePlayer(System &sys, Surface &screen, audio::Mixer *mixer, GameFiles files);
    ~MoviePlayer();

    // Where a movie is: the game folder's MOVIES folder (where the CD keeps
    // them), else the game folder itself.
    static std::optional<std::filesystem::path> find(const GameFiles &files, std::string_view name);

    // Queues movies to play in turn (missing ones left out); returns how
    // many were found.
    int play(std::initializer_list<std::string_view> names);
    bool playing() const { return _active; }
    // The keys the release's Bink player takes (docs/engines/newworlds/formats/media.md#movies):
    // Escape or '.' ends the movie playing (the next queued one plays, as
    // each was its own run of the player), Space pauses or resumes, Return
    // resumes. A click does nothing. Losing the focus pauses it too.
    void handleEvent(const Event &ev);
    bool paused() const { return _userPaused || _focusPaused; }
    // Shows the frame due (playing() turns false after the last movie).
    void update(uint64_t nowMs);
    void stop();

private:
    bool startNext(uint64_t nowMs);
    void endMovie();
    double clock(uint64_t nowMs);
    void draw();

    System &_sys;
    Surface &_screen;
    audio::Mixer *_mixer;
    GameFiles _files;
    std::deque<std::filesystem::path> _queue;
    bink::Movie _movie;
    bool _active = false;
    bool _open = false;
    audio::SoundHandle _sound = audio::kNoSound;
    uint64_t _startMs = 0; // when the movie started (its clock without sound)
    double _lastClock = 0; // the clock at lastClockMs_
    uint64_t _lastClockMs = 0;
    bool _userPaused = false;
    bool _focusPaused = false;
    std::vector<uint8_t> _rgba;
};

} // namespace reluva::newworlds
