// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/game/breakage.h"

#include "engines/tilepuzzle/game/solution.h"

#include <algorithm>

namespace reluva::tilepuzzle {

namespace {

const char *deathText(Death death) {
    switch (death) {
    case Death::kDrowned:
        return "the player drowns";
    case Death::kBurned:
        return "the player burns";
    case Death::kFell:
        return "the player falls";
    case Death::kVenom:
        return "the venom gets the player";
    case Death::kDart:
        return "a dart gets the player";
    case Death::kBlast:
        return "the blast gets the player";
    case Death::kMine:
        return "the player steps on a mine";
    case Death::kSpear:
        return "a spear gets the player";
    case Death::kTime:
        return "time is up";
    default:
        return "the player is caught";
    }
}

// What the exit still asks for; empty for nothing.
std::string wantedText(const Breakage &breakage) {
    if (breakage.gems > 0)
        return std::to_string(breakage.gems) + (breakage.gems == 1 ? " gem is" : " gems are") + " still to be found";
    if (breakage.goals > 0)
        return std::to_string(breakage.goals) + (breakage.goals == 1 ? " goal square has" : " goal squares have") +
               " no boulder";
    return {};
}

} // namespace

Breakage findBreakage(const Level &level, const std::string &run, const Level *worked) {
    Recording recording;
    if (run.empty() || Recording::parse(run, recording) || proveRun(level, run).solved)
        return {};
    World now(level);
    // Without the level as it was, it's held against itself, and only the end shows.
    World before(worked ? *worked : level);
    // The whole level may have been moved over since.
    const int dx = now.player().x - before.player().x;
    const int dy = now.player().y - before.player().y;
    const auto found = [&now](Breakage::Kind kind, int ticks, int move, Cell cell) {
        return Breakage{kind, ticks, move, cell, std::max(0, now.gemsLeft()), now.goalsLeft(), now.death()};
    };
    Recording::Place at;
    int lastMoved = 0;
    for (int i = recording.ticks() + kTicksAfter; i > 0 && now.status() == Status::kPlaying; --i) {
        const Direction held = recording.next(at);
        const int moves = now.moves();
        const bool ready = now.ready();
        now.tick(held);
        before.tick(held);
        const Mover &p = now.player();
        const Cell there{before.player().x + dx, before.player().y + dy};
        if (now.status() == Status::kDied)
            break;
        if (ready && now.moves() == moves && before.moves() > moves) {
            const bool exit = now.inside(there.x, there.y) && now.ground(there.x, there.y) == Ground::kExit;
            return found(exit ? Breakage::Kind::kExitShut : Breakage::Kind::kBlocked, now.ticks() - 1, moves + 1,
                         there);
        }
        if (p.x != there.x || p.y != there.y)
            return found(Breakage::Kind::kElsewhere, now.ticks() - 1, now.moves(), {p.x, p.y});
        if (now.moves() > moves || !ready)
            lastMoved = now.ticks();
    }
    const Cell here{now.player().x, now.player().y};
    if (now.status() == Status::kDied)
        return found(Breakage::Kind::kDied, now.ticks(), now.moves(), here);
    return found(Breakage::Kind::kUnfinished, lastMoved, now.moves(), here);
}

std::string breakageText(const Breakage &breakage) {
    const std::string at = "At move " + std::to_string(breakage.move) + " ";
    const std::string wanted = wantedText(breakage);
    switch (breakage.kind) {
    case Breakage::Kind::kBlocked:
        return at + "the player can't go on.";
    case Breakage::Kind::kExitShut:
        return at + "the exit is shut: " + wanted + ".";
    case Breakage::Kind::kElsewhere:
        return at + "the player goes another way than before.";
    case Breakage::Kind::kDied:
        return at + deathText(breakage.death) + ".";
    case Breakage::Kind::kUnfinished:
        return "After its last move, " + (wanted.empty() ? "the player isn't at the exit" : wanted) + ".";
    default:
        return {};
    }
}

} // namespace reluva::tilepuzzle
