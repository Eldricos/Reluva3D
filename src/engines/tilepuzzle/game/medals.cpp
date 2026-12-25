// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/game/medals.h"

#include "engines/tilepuzzle/game/solution.h"

namespace reluva::tilepuzzle {

const char *medalName(Medal medal) {
    switch (medal) {
    case Medal::kGold:
        return "Gold";
    case Medal::kSilver:
        return "Silver";
    case Medal::kBronze:
        return "Bronze";
    default:
        return "";
    }
}

MedalMoves medalMoves(const Level &level) {
    if (level.medals.gold > 0)
        return level.medals;
    const Proof proof = prove(level);
    if (!proof.solved)
        return {};
    // A fifth more for silver and a half for bronze, rounded up.
    return {proof.moves, proof.moves + (proof.moves + 4) / 5, proof.moves + (proof.moves + 1) / 2};
}

Medal medalFor(const MedalMoves &most, int moves) {
    if (most.gold == 0 || moves < 0 || moves > most.bronze)
        return Medal::kNone;
    return moves <= most.gold ? Medal::kGold : moves <= most.silver ? Medal::kSilver : Medal::kBronze;
}

} // namespace reluva::tilepuzzle
