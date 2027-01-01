// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>

namespace reluva::gamepp {

/** Ways a value goes towards another, by no more than a step at a time. */
///@{
/** No faster than half of what's left (0x6033b0). */
float moveSmoothly(float from, float to, float step);
/** The same of whole numbers (0x60c370). */
int32_t moveSmoothly(int32_t from, int32_t to, int32_t step);
/** The same of angles, the short way round (0x575a10). */
int32_t turnSmoothly(int32_t from, int32_t to, int32_t step);
/** Of angles, a whole step at a time (0x5756d0). */
int32_t turnSteadily(int32_t from, int32_t to, int32_t step);
///@}

} // namespace reluva::gamepp
