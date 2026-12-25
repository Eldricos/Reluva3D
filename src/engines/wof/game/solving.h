// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/wof/game/answer.h"
#include "engines/wof/game/rules.h"
#include "engines/wof/game/stage.h"

#include <cstdint>
#include <functional>
#include <optional>

namespace reluva::wof {

/**
 * Solving a puzzle, in a round or in the bonus round: what's hidden is shown
 * as gaps, for a person to fill in against the clock or the computer to fill in
 * by itself.
 */
class Solving {
public:
    /** How it came out, once it has been said. */
    enum class Outcome {
        kRight, // not said yet
        kWrong,
        kLate, // and the scores are back in the answer's place
    };
    /** What follows it. */
    using Done = std::function<void(Outcome)>;

    /** `stage` must outlive it. */
    explicit Solving(Stage &stage) : _stage(stage), _flow(stage.flow), _screen(stage.screen), _players(stage.players) {}

    /**
     * Asks for the answer.
     * @param letters The puzzle, which must outlive it.
     * @param computer Whether the computer gives it, which is always right.
     * @param evenIfWhole Whether the puzzle is shown as text even with nothing hidden.
     */
    void begin(const Letters &letters, bool computer, bool evenIfWhole, Done done);

private:
    void ask();
    void beginAnswer();
    void type(uint32_t key);
    void finish(Outcome outcome);

    Stage &_stage;
    Flow &_flow;
    Screen &_screen;
    const Players &_players;
    std::optional<Answer> _answer;
    bool _computer = false;
    Done _done;
};

} // namespace reluva::wof
