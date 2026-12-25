// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/familyfeud/formats/player_files.h"
#include "engines/familyfeud/formats/questions.h"
#include "engines/familyfeud/game/random.h"

#include <functional>

namespace reluva::familyfeud {

/** Reads a question file, as GameData::questions() does; `number` is from 1. */
using QuestionSource = std::function<Error(bool fastMoney, int number, QuestionFile &out)>;

/**
 * Draws the questions for a game's rounds, or for Fast Money, among those
 * `flags` says haven't been asked, and marks them there. Once all have been,
 * it starts over. A file that can't be read is passed over; fails if none can.
 */
Error drawQuestions(const QuestionSource &source, bool fastMoney, Random &random, QuestionFlags &flags,
                    QuestionSet &out);

} // namespace reluva::familyfeud
