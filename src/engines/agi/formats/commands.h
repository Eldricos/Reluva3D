// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string_view>

namespace reluva::agi {

/**
 * A command of the scripts' language: an action, or a test made by an `if`.
 *
 * `arguments` has a letter for each argument, a byte each: `n` a number,
 * `v` a variable, `f` a flag, `o` an object on the screen, `m` one of the
 * script's messages, `s` a string, `c` a controller (a key's or a menu
 * item's number).
 */
struct Command {
    uint8_t number = 0;
    std::string_view name;
    std::string_view arguments;
};

/** The action that ends a script. */
constexpr uint8_t kReturnAction = 0;
/** The test whose arguments are words, a byte with how many first. */
constexpr uint8_t kSaidTest = 14;

/** An action by its number; null for one that isn't known, as no game here uses it. */
const Command *findAction(uint8_t number);
/** A test by its number; null for one that isn't known. */
const Command *findTest(uint8_t number);

} // namespace reluva::agi
