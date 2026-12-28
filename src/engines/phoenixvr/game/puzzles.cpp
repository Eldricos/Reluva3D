// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/puzzles.h"

#include "engines/phoenixvr/game/interpreter.h"

#include <algorithm>

namespace reluva::phoenixvr {

void Puzzles::create(const std::string &status, int mode, std::vector<std::string> steps) {
    SavedPuzzle puzzle{status, uint32_t(mode), std::move(steps), {}};
    puzzle.expected.assign(puzzle.steps.size(), 1);
    for (SavedPuzzle &p : _puzzles)
        if (p.name == status) {
            p = std::move(puzzle);
            return;
        }
    _puzzles.push_back(std::move(puzzle));
}

bool Puzzles::setSolution(const std::string &status, const std::vector<int> &values) {
    for (SavedPuzzle &p : _puzzles)
        if (p.name == status) {
            for (size_t n = 0; n < values.size() && n < p.expected.size(); n++)
                p.expected[n] = uint32_t(values[n]);
            return true;
        }
    return false;
}

bool Puzzles::set(Interpreter &in, const std::string &step, std::optional<int> value) const {
    const SavedPuzzle *puzzle = nullptr;
    size_t at = 0;
    for (const SavedPuzzle &p : _puzzles) {
        const auto it = std::find(p.steps.begin(), p.steps.end(), step);
        if (it != p.steps.end()) {
            puzzle = &p;
            at = size_t(it - p.steps.begin());
            break;
        }
    }
    if (!puzzle)
        return false;
    const int v = value.value_or(int(puzzle->expected[at]));
    const auto done = [&](size_t n) { return in.variable(puzzle->steps[n]).value_or(0) == float(puzzle->expected[n]); };
    if (puzzle->mode == kInOrder) {
        // The steps done are passed over; the first not done has to be this one, with its value. It is set even if
        // a later one isn't done yet, but the status then waits (0x4305e7).
        for (size_t n = 0; n < puzzle->steps.size(); n++) {
            if (done(n))
                continue;
            if (puzzle->steps[n] != step || v != int(puzzle->expected[n]))
                return true;
            in.setVariable(step, float(v));
        }
    } else if (puzzle->mode == kAnyOrder) {
        in.setVariable(step, float(v));
        for (size_t n = 0; n < puzzle->steps.size(); n++)
            if (!done(n))
                return true;
    } else {
        return true;
    }
    // Done: once, then once more each time after (0x430687).
    const float status = in.variable(puzzle->name).value_or(0);
    in.setVariable(puzzle->name, status < 1 ? 1 : status + 1);
    return true;
}

} // namespace reluva::phoenixvr
