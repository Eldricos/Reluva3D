// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>

/**
 * The testbed's picture, 320 x 200: a plasma in palette indices 0 to 254,
 * moving only by its palette's turning, as games of the era moved theirs;
 * 255 is white. The testbed shows it, and the launcher's display profiles
 * show their looks on it.
 */
namespace reluva::test_pattern {

constexpr int kWidth = 320;
constexpr int kHeight = 200;

/** The plasma's indices, into `out` (made 320 x 200, CLUT8). */
void indices(Surface &out);
/** The palette at `ms` milliseconds: one turn in about 6.3 seconds. */
void palette(uint64_t ms, Color (&out)[256]);
/** The picture at `ms` milliseconds, through its palette, into `out` (made 320 x 200, RGBA32). */
void picture(uint64_t ms, Surface &out);

} // namespace reluva::test_pattern
