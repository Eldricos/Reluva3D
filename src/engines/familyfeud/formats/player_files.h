// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/formats/questions.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

// The two files playing Family Feud writes: its champions, champs.lst
// (docs/engines/familyfeud/formats/champs-lst.md), and the questions it has
// asked, flags.ff (docs/engines/familyfeud/formats/flags-ff.md).

namespace reluva::familyfeud {

constexpr size_t kMaxChampions = 10;
constexpr size_t kChampionNameRoom = 15; // the letters a player can type

/** A family that has won. */
struct Champion {
    std::string name;
    int32_t winnings = 0; // dollars
};

/**
 * The champions, in the file's order. A name edited by hand to more than
 * 16 letters is cut there; any file gives some list, if only an empty one.
 */
std::vector<Champion> readChampions(std::span<const uint8_t> file);
/** The file for those champions, the first kMaxChampions of them. */
std::vector<uint8_t> writeChampions(std::span<const Champion> champions);

/** For each question file and each of its sets, whether it's been asked: 0 if not. */
struct QuestionFlags {
    std::array<std::array<int, kSetsPerFile>, kRoundFiles> rounds{};
    std::array<std::array<int, kSetsPerFile>, kRoundFiles> fastMoney{}; // only the first kFastMoneyFiles mean anything
};

/** The flags; all 0 if the file is cut short, as the game takes it. */
QuestionFlags readQuestionFlags(std::span<const uint8_t> file);
/** The file for those flags. */
std::vector<uint8_t> writeQuestionFlags(const QuestionFlags &flags);

} // namespace reluva::familyfeud
