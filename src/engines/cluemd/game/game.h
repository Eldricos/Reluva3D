// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "engines/engine.h"

namespace reluva::cluemd {

/** GameTarget::settings the game reads. */
///@{
constexpr const char *kRandomNumbers = "random_numbers"; ///< kReluvaNumbers, or kOriginalNumbers.
constexpr const char *kReluvaNumbers = "reluva";
constexpr const char *kOriginalNumbers = "original";
constexpr const char *kComputerLevels = "computer_levels"; ///< kOneLevel, or kThreeLevels.
constexpr const char *kOneLevel = "one";
constexpr const char *kThreeLevels = "three";
constexpr const char *kGraphics = "graphics"; ///< kEgaGraphics, or kCgaGraphics.
constexpr const char *kEgaGraphics = "ega";
constexpr const char *kCgaGraphics = "cga";
constexpr const char *kPictureShape = "picture_shape"; ///< kMonitorShape, or kSquarePixels.
constexpr const char *kMonitorShape = "monitor";
constexpr const char *kSquarePixels = "square";
constexpr const char *kSeed = "seed"; ///< A number to start them from, for tests; otherwise it's a new one each time.
///@}

/** Plays the game, from its title until the player leaves. */
Error play(System &system, const GameTarget &target);

} // namespace reluva::cluemd
