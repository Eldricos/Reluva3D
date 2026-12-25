// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/formats/questions.h"
#include "engines/familyfeud/game/typed_line.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace reluva::familyfeud {

/**
 * Tells which of a question's answers a typed one counts as. It forgives
 * spelling as the original does, oddities included, and in the original's
 * order, which decides between two that would both fit
 * (docs/engines/familyfeud/systems/answers.md).
 */
class Matcher {
public:
    /** The letters it exchanges: Program::pairSwaps() and Program::letterSwaps(). */
    Matcher(std::vector<std::string> pairSwaps, std::vector<std::string> letterSwaps)
        : _pairSwaps(std::move(pairSwaps)), _letterSwaps(std::move(letterSwaps)) {}

    /**
     * The answer's place among `answers`, or nothing if it's wrong. An answer
     * that had to be respelt to fit may stay so in `line`: Fast Money shows it.
     */
    std::optional<size_t> find(std::span<const Answer> answers, TypedLine &line) const;

private:
    std::vector<std::string> _pairSwaps;
    std::vector<std::string> _letterSwaps;
};

} // namespace reluva::familyfeud
