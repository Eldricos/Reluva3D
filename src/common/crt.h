// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"

#include <array>
#include <string>

/**
 * The CRT model's rules (docs/common/graphics/presentation.md), shared by
 * the post stage's shader (which has them again in GLSL) and the basic
 * tier: masks by the window's pixels, and the lines a picture line shows
 * as.
 */
namespace reluva::crt {

/** The mask's pattern repeats every width x height window pixels. */
void maskPeriod(DisplayOptions::Mask type, int &width, int &height);
/**
 * What the mask lets through at window pixel (x, y), red, green and blue:
 * 1 for the phosphor there, 1 - strength (0 to 1) for the others and the
 * slot mask's gaps.
 */
std::array<float, 3> mask(DisplayOptions::Mask type, int x, int y, float strength);
/**
 * The tube's lines a picture line shows as: 2 where it's double-scanned
 * (doubleScan on, or auto and the picture 240 lines or fewer, as VGA
 * showed its 200-line modes), else 1.
 */
int linesPerRow(const DisplayOptions &options, int pictureHeight);
/**
 * Sets the CRT model's options as a preset has them: "pc" (a PC monitor),
 * "tv", "arcade", or "lcd" (none of the CRT's looks). The rest are kept.
 * @return false for a name that's none of them, the options untouched.
 */
bool applyPreset(DisplayOptions &options, const std::string &name);

} // namespace reluva::crt
