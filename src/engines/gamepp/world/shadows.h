// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/formats/maps.h"
#include "engines/gamepp/scene/scene.h"
#include "engines/gamepp/snapshot.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::gamepp {

/**
 * The soft pictures on the ground under what stands or flies over it
 * (docs/engines/gamepp/systems/shadows.md). The scripts add each again
 * before every picture that changes them.
 */
class Shadows {
public:
    struct Shadow {
        uint32_t picture = 0;
        Model::Vec3 place{}; ///< Of what casts it.
        SceneColour colour{};
        int32_t yaw = 0;
        bool shown = false;
        std::array<float, 2> least{}; ///< In x and z, of the box it's under, from `place`.
        std::array<float, 2> most{};
        void keep(Snapshot &s) { s(picture, place, colour, yaw, shown, least, most); }
    };

    /** @param stage What they're drawn in. */
    void start(int32_t stage) { _stage = stage; }
    void setPicture(uint32_t number, const std::string &name);
    /** One more; the first since a picture was drawn puts away those before it. */
    void add(const Shadow &shadow);
    /** Adds them to what their stage draws. @param ground What they lie on; nullptr draws none. */
    void draw(Scene &scene, const HeightMap *ground);

    void keep(Snapshot &s) { s(_stage, _pictures, _shadows, _drawn); }

private:
    int32_t _stage = -1; ///< -1 for none yet.
    std::vector<std::string> _pictures;
    std::vector<Shadow> _shadows;
    bool _drawn = false;
};

} // namespace reluva::gamepp
