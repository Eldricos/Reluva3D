// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstdint>

// The game's angles: 65536 to a turn, with its own tables for them.
namespace reluva::gamepp {

constexpr double kAnglesADegree = 65536.0 / 360;
constexpr double kAnglesARadian = 65536.0 / (2 * 3.141592025756836); // the program's pi, a float

float sineOf(int32_t angle);
float cosineOf(int32_t angle);
/** The angle from the second axis to the point `across` along the first and `along` the second. */
int32_t angleOf(float across, float along);
/** The matrix that turns by a roll, a pitch and a yaw, the row vectors of its axes one after another. */
std::array<float, 9> turned(int32_t roll, int32_t pitch, int32_t yaw);
/** The same, for what looks along a vector of any length; one straight up or down looks down. */
std::array<float, 9> facing(const std::array<float, 3> &ahead, int32_t roll);

} // namespace reluva::gamepp
