// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string>
#include <string_view>

// How TorqueScript turns text into numbers and back, as the program does it
// (docs/engines/tgb/games/majestymanor/systems/scripts.md, Values).

namespace reluva::tgb {

/** A number in six digits: "0.333333", "1e+006", "1.#INF". */
std::string numberText(double value);
/** A number with so many digits after the point. */
std::string fixedText(double value, int digits);
/** A whole number: its low 32 bits, signed. */
std::string integerText(int64_t value);

/** The number a text starts with, in 32 bits; 0 for none. */
float textNumber(std::string_view text);
/** The whole number a text starts with, held within 32 bits; 0 for none. */
int32_t textInteger(std::string_view text);
/** The same for a text in a sum as the script is compiled, where "true" is 1. */
float writtenNumber(std::string_view text);

/** A number without its fraction, in 64 bits; what doesn't fit is the lowest there is. */
int64_t wholeNumber(double value);

} // namespace reluva::tgb
