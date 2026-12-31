// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/pages/picture.h"
#include "engines/gamepp/scene/scene.h"

#include "common/types.h"

#include <vector>

namespace reluva::gamepp {

/** Draws the stages over a picture without a GPU, 4 across to 3 down whatever its shape. */
void paint(Surface &screen, const std::vector<SceneView> &views, TextureStore &textures);

} // namespace reluva::gamepp
