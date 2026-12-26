// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/imuse.h"
#include "engines/jedi/game_files.h"
#include "engines/jedi/world/mission_state.h"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reluva::jedi {

/**
 * The two tunes of a mission, and how the music gets from one to the other:
 * at the markers in it, over a piece made for that
 * (docs/engines/jedi/games/darkforces/systems/music.md).
 */
class MissionTunes {
public:
    using Music = std::shared_ptr<const audio::MidiTracks>;
    /** Picks one of so many, from 0. */
    using Pick = std::function<int(int count)>;

    explicit MissionTunes(Pick pick) : _pick(std::move(pick)) {}

    /** Reads a mission's, by its number from 1. A tune that can't be read is never played. */
    void open(const GameFiles &files, int mission);
    void set(MissionMood mood, Music tune) { tuneOf(mood).music = std::move(tune); }

    /** Goes over to the tune for a mood, as soon as the music lets it. */
    void setMood(audio::ImuseSequencer &sequencer, MissionMood mood);
    /** To be called as the music comes to each of its markers. */
    void pass(audio::ImuseSequencer &sequencer, const std::string &marker);

private:
    struct Tune {
        Music music;
        int lastPlace = 0; // that it was entered at, a measure
    };
    // What the next markers are waited for to do.
    enum class Wait {
        kNothing,
        kToLeave, // the tune that's playing
        kToCross, // from the piece between the tunes
        kToEnter, // the new tune, at one of its places
    };

    Tune &tuneOf(MissionMood mood) { return _tunes[mood == MissionMood::kFight ? 1 : 0]; }
    void wait(Wait what, const Tune &in);
    void leave(audio::ImuseSequencer &sequencer, const std::string &marker);
    void cross(audio::ImuseSequencer &sequencer, const std::string &marker);
    void enter(audio::ImuseSequencer &sequencer, const std::string &marker);
    std::vector<int> placesIn(const std::string &marker) const;

    Pick _pick;
    std::array<Tune, 2> _tunes;
    bool _hasMood = false;
    MissionMood _mood = MissionMood::kStalk;
    Wait _wait = Wait::kNothing;
    const Tune *_waitsIn = nullptr; // the tune whose markers they are
    const Tune *_playing = nullptr;
    int _bridge = 1; // the track with the piece between the tunes
    audio::ImuseSequencer::Place _left;
};

/** A mission's music, on a player that's lent to it: it starts with it, and ends with it. */
class MissionMusic {
public:
    /** What it's given has to outlive it. */
    MissionMusic(audio::ImusePlayer &player, const GameFiles &files, int mission);
    ~MissionMusic();
    MissionMusic(const MissionMusic &) = delete;
    MissionMusic &operator=(const MissionMusic &) = delete;

    /** Up to audio::kImuseMaxVolume. */
    void setVolume(int volume);
    void setMood(MissionMood mood);
    /** Silences it and holds it where it is, or has it go on. */
    void pause(bool on);

private:
    audio::ImusePlayer &_player;
    MissionTunes _tunes; // only for use where the player is conducted
    int _volume = 0;
    bool _paused = false;
};

} // namespace reluva::jedi
