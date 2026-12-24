// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::stacademy {

/** Where something is at one frame of a scene. */
struct SceneKey {
    int frame = 0;
    std::array<float, 3> position{};
    std::array<float, 3> angles{}; ///< Heading, pitch and bank, in degrees.
    std::array<float, 3> scale{1, 1, 1};
};

/** One model of a scene, or a point that others hang from. */
struct SceneObject {
    std::string file; ///< The model's, on the artist's disk; empty for a point.
    std::string name; ///< A point's.
    int parent = -1;  ///< In Scene::objects.
    std::vector<SceneKey> keys;
};

/** A LightWave scene (`.LWS`; docs/engines/stacademy/formats/lws.md): how a ship's or object's models go together. */
struct Scene {
    int firstFrame = 1;
    int lastFrame = 1;
    float framesPerSecond = 30.0f;
    std::vector<SceneObject> objects;
};

/** Reads a scene. Its lights and camera are left. */
Error readScene(const uint8_t *data, size_t size, Scene &out);

} // namespace reluva::stacademy
