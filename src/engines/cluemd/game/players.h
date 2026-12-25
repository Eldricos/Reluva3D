// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/formats/program_data.h"

#include <array>
#include <cstdint>
#include <string>

namespace reluva::cluemd {

/** Who plays a suspect, in the order of GameText::players. */
enum class PlayerKind : uint8_t { kNeutral, kHuman, kComputer1, kComputer2, kComputer3 };
constexpr int kPlayerKinds = 5;
constexpr bool isComputer(PlayerKind kind) {
    return kind >= PlayerKind::kComputer1;
}
/** A computer player's level, from 0. */
constexpr int levelOf(PlayerKind kind) {
    return int(kind) - int(PlayerKind::kComputer1);
}

/** One of the suspects, as the players chose it to be played. */
struct Player {
    PlayerKind kind = PlayerKind::kNeutral;
    std::string name; ///< What they typed: up to kLongestName characters, perhaps none.
};
constexpr size_t kLongestName = 7;
constexpr int kFewestPlayers = 3;

/** Every suspect, in the order of GameText::suspects. */
using Players = std::array<Player, kSuspects>;

} // namespace reluva::cluemd
