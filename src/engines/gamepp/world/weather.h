// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/scene/scene.h"
#include "engines/gamepp/snapshot.h"

#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace reluva::gamepp {

/**
 * Snow or rain: small pictures that fall through a box, and go round to its
 * other side where they leave it. The box is always drawn round the camera
 * (docs/engines/gamepp/systems/particles.md).
 */
class Weather {
public:
    /** With nothing falling. @param half Half of how long each of the box's sides is. */
    void start(float half) { _half = half; }
    void setPicture(const std::string &name) { _picture = name; }
    void setStage(int32_t stage) { _stage = stage; }
    void show(bool shown) { _shown = shown; }
    /** In a frame. @param spin In 65536ths of a turn. */
    void setVelocity(const Model::Vec3 &velocity, int32_t spin);
    void setSize(float size) { _size = size; }
    void setColour(const SceneColour &colour) { _colour = colour; }
    /** New ones come anywhere in the box. */
    void setCount(std::mt19937 &generator, int32_t count);

    /** One frame. */
    void update();
    /** Adds them to what their stage draws. @param part How far it is to the next frame. */
    void draw(Scene &scene, float part) const;
    void keep(Snapshot &s) { s(_picture, _stage, _shown, _half, _size, _velocity, _spin, _colour, _flakes); }

private:
    struct Flake {
        Model::Vec3 place{};
        Model::Vec3 before{}; ///< A frame ago.
        int32_t angle = 0;
        int32_t angleBefore = 0;
        void keep(Snapshot &s) { s(place, before, angle, angleBefore); }
    };

    std::string _picture;
    int32_t _stage = -1;
    bool _shown = true;
    float _half = 0;
    float _size = 0;
    Model::Vec3 _velocity{};
    int32_t _spin = 0;
    SceneColour _colour{0, 0, 0, 1};
    std::vector<Flake> _flakes;
};

} // namespace reluva::gamepp
