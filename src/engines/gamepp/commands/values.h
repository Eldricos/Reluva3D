// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/scene/scene.h"

#include <cstddef>
#include <cstdint>

namespace reluva::gamepp {

/** The words of a command's part. */
constexpr size_t kPart = 3;
/** The word of an operator's first part after itself, of those before it there being one. */
constexpr size_t kGiven = 4;

/** A Color as a colour of the scene; its red, green and blue go to 127 (0x8703f0 is white). */
SceneColour colourOf(uint32_t packed);

/** The word of a Sky that has the number of what shows it. */
constexpr uint32_t kSkyInstance = 23;

/** Vectors and Transformations, as the scripts keep them. */
///@{
Model::Vec3 vectorOf(const uint32_t *words);
void putVector(uint32_t *words, const Model::Vec3 &v);
Placed placedOf(const uint32_t *words);
void putPlaced(uint32_t *words, const Placed &placed);
///@}

} // namespace reluva::gamepp
