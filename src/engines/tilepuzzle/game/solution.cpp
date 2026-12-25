// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/game/solution.h"

#include "engines/tilepuzzle/game/world.h"

#include <string_view>

namespace reluva::tilepuzzle {

namespace {

constexpr std::string_view kLetters = "URDLW"; // in Direction's order
constexpr int kLongest = 3600 * kTicksPerSecond;
// The last move may still be under way, or ice carrying the player on.
constexpr int kTicksAfter = 10 * kTicksPerSecond;

} // namespace

void Recording::add(Direction held) {
    if (_runs.empty() || _runs.back().held != held)
        _runs.push_back({held, 0});
    ++_runs.back().ticks;
}

std::string Recording::text() const {
    std::string out;
    for (const Run &r : _runs)
        out += kLetters[size_t(r.held)] + std::to_string(r.ticks);
    return out;
}

Error Recording::parse(const std::string &text, Recording &out) {
    Recording made;
    int total = 0;
    for (size_t i = 0; i < text.size();) {
        const size_t letter = kLetters.find(text[i++]);
        int ticks = 0;
        while (i < text.size() && text[i] >= '0' && text[i] <= '9' && ticks <= kLongest)
            ticks = ticks * 10 + (text[i++] - '0');
        total += ticks;
        if (letter == std::string_view::npos || ticks == 0 || total > kLongest)
            return Error::fail("the solution isn't one");
        made._runs.push_back({Direction(letter), ticks});
    }
    out = std::move(made);
    return Error::success();
}

int Recording::ticks() const {
    int total = 0;
    for (const Run &r : _runs)
        total += r.ticks;
    return total;
}

void Recording::cut(int ticks) {
    const Place end = placeOf(ticks);
    if (end.run == _runs.size())
        return;
    _runs[end.run].ticks = end.ticks;
    _runs.resize(end.run + (end.ticks > 0 ? 1 : 0));
}

Recording::Place Recording::placeOf(int ticks) const {
    Place at{0, ticks};
    while (at.run < _runs.size() && at.ticks >= _runs[at.run].ticks)
        at.ticks -= _runs[at.run++].ticks;
    return at;
}

Direction Recording::next(Place &at) const {
    if (at.run >= _runs.size())
        return Direction::kNone;
    const Run &r = _runs[at.run];
    if (++at.ticks == r.ticks)
        at = {at.run + 1, 0};
    return r.held;
}

Proof proveRun(const Level &level, const std::string &run) {
    Recording moves;
    if (run.empty() || Recording::parse(run, moves))
        return {};
    World world(level);
    Recording::Place at;
    for (int i = moves.ticks() + kTicksAfter; i > 0 && world.status() == Status::kPlaying; --i)
        world.tick(moves.next(at));
    return {world.status() == Status::kWon, world.ticks(), world.moves()};
}

Proof prove(const Level &level) {
    return proveRun(level, level.solution);
}

} // namespace reluva::tilepuzzle
