// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/agi/formats/commands.h"
#include "engines/agi/formats/logic.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::agi {

/** One test of an `if`. */
struct Test {
    const Command *command = nullptr;
    std::vector<uint8_t> arguments;
    std::vector<uint16_t> words; ///< `said`'s word groups; empty for the others.
    bool negated = false;
};

/** An instruction of a logic's code. */
struct Instruction {
    /** Something done, or where the script goes next. */
    enum class Kind { kAction, kIf, kGoto };

    Kind kind = Kind::kAction;
    size_t offset = 0; ///< Where it starts, in the code.
    /** kAction: what it does, and with what. */
    ///@{
    const Command *action = nullptr;
    std::vector<uint8_t> arguments;
    ///@}
    /** kIf: true when each group has a test that is; a group of more than one is an "or". */
    std::vector<std::vector<Test>> tests;
    /** kGoto: where it goes; kIf: where it goes when it isn't true. */
    size_t target = 0;
};

/**
 * Reads a logic's code into instructions.
 * @return An error, with where, if it has a command that isn't known, is
 *         cut short, or goes to where no instruction starts.
 */
Error parseCode(std::span<const uint8_t> code, std::vector<Instruction> &out);

/** An instruction as text, its messages quoted from `logic`: `print("Hello")`. */
std::string describe(const Instruction &instruction, const Logic &logic);

} // namespace reluva::agi
