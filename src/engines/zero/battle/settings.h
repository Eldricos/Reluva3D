// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/classes.h"

#include <array>
#include <string>
#include <vector>

/** Values of classes' settings, which are all text, as what they stand for. */
namespace reluva::zero {

constexpr float kDegree = 0.0174533f; // as the program has it

float number(const std::string &value);
int whole(const std::string &value);
float degrees(const std::string &value); ///< In radians.
bool truth(const std::string &value);
/** All there are, to the first that isn't one. */
std::vector<float> numbers(const std::string &value);
gfx::Vec3 vector(const std::string &value);
/** Four numbers up to 255; without the fourth it's full. */
std::array<float, 4> color(const std::string &value);
/** A sound's name, without what some have after it ("defer"). */
std::string firstWord(const std::string &value);
/** What's between spaces. */
std::vector<std::string> words(const std::string &value);
HealthType healthTypeOf(const std::string &value);

} // namespace reluva::zero
