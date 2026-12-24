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

Proof prove(const Level &level) {
    Recording moves;
    if (level.solution.empty() || Recording::parse(level.solution, moves))
        return {};
    World world(level);
    for (const Recording::Run &r : moves.runs())
        for (int i = 0; i < r.ticks && world.status() == Status::kPlaying; ++i)
            world.tick(r.held);
    for (int i = 0; i < kTicksAfter && world.status() == Status::kPlaying; ++i)
        world.tick(Direction::kNone);
    return {world.status() == Status::kWon, world.ticks()};
}

} // namespace reluva::tilepuzzle
