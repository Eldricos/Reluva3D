// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

namespace reluva::director {

/** How many steps the pattern dissolve has: a pixel more of each 8 by 8 at every one. */
constexpr int kDissolveSteps = 64;

/**
 * The pattern dissolve part of the way: `out` gets `after`'s pixels where
 * they have come, else `before`'s. All three are kRGBA32 and of one size.
 * @param step From 0, all `before`, to kDissolveSteps, all `after`.
 */
void dissolve(const Surface &before, const Surface &after, int step, Surface &out);

} // namespace reluva::director
