// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/scoobydoo/formats/scenes.h"
#include "engines/scoobydoo/formats/scripts.h"
#include "engines/scoobydoo/game/animation_player.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace reluva::scoobydoo {

/** A line a sequence has spoken: which, who says it, and when it starts. */
struct SceneLine {
    ResourceRef line; // the sound and its file
    uint16_t speaker = 0;
    uint32_t at = 0; // in milliseconds since the scene opened
};

/** A film a sequence has played: which, and when it starts. */
struct SceneFilm {
    ResourceRef film; // the film and its file
    uint32_t at = 0;  // in milliseconds since the scene opened
};

/**
 * Plays a scene: its pictures where they stand, what can be clicked
 * playing its first part, and the characters standing, each animation
 * at its own frames' times. Now and then one of the characters standing
 * plays one of their idle parts, and then stands again. A sequence run
 * in it has the characters speak and play their parts, and changes what
 * shows (docs/engines/scoobydoo/games/jinx/systems/scripts.md, Playing a
 * scene, Running a sequence).
 */
class ScenePlayer {
public:
    /** What a line's sound gives: how long it plays, and its lips, a value each 40 milliseconds. */
    struct LineSound {
        uint32_t milliseconds = 0;
        std::vector<uint8_t> lips;
    };
    /** A line's sound, by the sound and its file as a sequence names them. */
    using LineInfo = std::function<LineSound(const ResourceRef &line)>;
    /** How long a film plays, in milliseconds, by the film and its file as a sequence names them. */
    using FilmLength = std::function<uint32_t(const ResourceRef &film)>;

    ScenePlayer() = default;
    // The players point into _animations.
    ScenePlayer(const ScenePlayer &) = delete;
    ScenePlayer &operator=(const ScenePlayer &) = delete;

    /**
     * Reads scene `index` from `scripts` (as readSceneLayout() does) and starts its animations.
     * @param seed Picks who plays which idle part when, the same each time for the same seed.
     */
    Error open(const ScriptFile &scripts, size_t index, uint32_t seed = 1);
    /**
     * Starts `Sequence` entry `index`, in place of any running. Its lines
     * last, and move the speaker's lips, as `lineInfo` says, and its
     * films last as `filmLength` says; without them they take no time.
     */
    Error run(size_t index, LineInfo lineInfo = {}, FilmLength filmLength = {});
    /** Moves every animation, and the sequence, on by `ms` milliseconds. */
    void advance(uint32_t ms);

    /** Whether a sequence is running. */
    bool running() const { return _step < _steps.size(); }
    /** What the sequences did that isn't drawn, since the last call: lines, films, items, flags. */
    std::vector<std::string> takeNotes();
    /** The lines started since the last call, to be heard from their times. */
    std::vector<SceneLine> takeLines();
    /** The films started since the last call, to be heard from their times. */
    std::vector<SceneFilm> takeFilms();
    /** The film playing over the whole screen, or null: what's drawn in place of the scene. */
    const ResourceRef *film() const { return _film ? &*_film : nullptr; }
    /** How far into the film playing it is, in milliseconds. */
    uint32_t filmTime() const { return _filmTime; }

    const ResourceRef &background() const { return _layout.background; }
    /** What's over the background now, in the order it's drawn: by depth, then as the scene lists it. */
    std::vector<ScenePiece> pieces() const;

private:
    // Runs the sequence's steps until one waits.
    void step();
    // Has one of the characters standing play an idle part.
    void fidget();
    // The player of person `person`'s animation, or -1.
    int personPlayer(uint16_t person) const;
    // Moves the speaker's mouth on to its shape for the line's time now.
    void moveLips();
    // Stops the speaker's mouth, and has them stand if they were talking.
    void stopLips();
    // Plays a film over the whole screen, in place of any playing.
    void playFilm(const ResourceRef &film);
    void note(std::string text);

    const ScriptFile *_scripts = nullptr;
    SceneLayout _layout;
    std::deque<ScriptAnimation> _animations;  // a deque, so the players' pointers into it stay good
    std::vector<AnimationPlayer> _players;    // one for each of the layout's animations, in its order
    std::vector<const SceneActor *> _playing; // the actor each player plays
    std::vector<bool> _hidden;                // for each of the layout's actors
    std::mt19937 _random;
    uint32_t _sinceFidget = 0; // in milliseconds
    uint32_t _clock = 0;       // since open(), in milliseconds

    std::vector<SequenceStep> _steps;
    size_t _step = 0;
    LineInfo _lineInfo;
    FilmLength _filmLength;
    uint16_t _speaker = 0;
    int _actor = -1;                           // the player step 2 chose
    std::vector<size_t> _busy;                 // players whose parts a wait waits for
    uint32_t _speaking = 0;                    // what's left of the line, in milliseconds
    int _lipsPlayer = -1;                      // the player whose mouth moves, or -1
    std::vector<uint8_t> _lips;                // the line's lips
    uint32_t _lineClock = 0;                   // since the line started, in milliseconds
    uint32_t _sinceLips = 0;                   // since the mouth last moved, in milliseconds
    size_t _lipShape = 0;                      // the mouth shown, in the actor's lips
    uint32_t _waiting = 0;                     // what's left of a timed wait, in milliseconds
    bool _waitForAll = false;                  // waiting for the line and the parts to end
    std::unique_ptr<ScriptAnimation> _overlay; // a whole-screen animation a sequence plays, while it plays
    std::unique_ptr<AnimationPlayer> _overlayPlayer;
    std::optional<ResourceRef> _film; // the film playing
    uint32_t _filmTime = 0;           // into it, in milliseconds
    uint32_t _filmLeft = 0;           // of it, in milliseconds
    std::vector<SceneFilm> _films;
    std::vector<std::string> _notes;
    std::vector<SceneLine> _lines;
};

} // namespace reluva::scoobydoo
