// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/carmen/formats/place.h"
#include "engines/carmen/formats/program.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::carmen {

/** The file the game keeps its agents' cases in, one after another (docs/engines/carmen/formats/saves.md). */
constexpr const char *kCasesFile = "SAVEGAME.DAT";
constexpr size_t kSavedCaseSize = 260;

/** A case an agent has put off. Its places are by their numbers, from 0. */
struct SavedCase {
    int hours = 0;    ///< That are left.
    int thief = 0;    ///< Their place among the suspects, from 0.
    int moves = 0;    ///< How many they make in all.
    int moved = 0;    ///< How many of those they've made.
    int warrant = 0;  ///< Whom it's for, from 1; 0 for nobody.
    int treasure = 0; ///< Which of the scene's it is, from 0.
    int year = 0;     ///< That the agent is in.
    std::array<int, kTraits> evidence{};
    uint16_t told = 0; ///< Which of the thief's traits have been, a bit for each.
    int here = 0;      ///< Where the agent is.
    int scene = 0;     ///< Where the theft was.
    int hideout = 0;   ///< Where the thief is.
    int last = 0;      ///< Where they were before that.
    Joins joins;       ///< Of all the places, as they were in the game it was saved in.

    bool operator==(const SavedCase &) const = default;
};

/** Reads one, and refuses it if it couldn't be played to its end. */
Error readSavedCase(std::span<const uint8_t> data, SavedCase &out);
/** Gives one's kSavedCaseSize bytes. */
std::vector<uint8_t> writeSavedCase(const SavedCase &saved);

} // namespace reluva::carmen
