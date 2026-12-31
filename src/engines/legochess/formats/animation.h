// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/legochess/formats/model.h"

#include <cstdint>
#include <vector>

namespace reluva::legochess {

/** An .ani: where a model's parts are in each frame (docs/engines/legochess/formats/ani.md). */
class Animation {
public:
    /** Reads the file, for a model of `parts` parts: every frame has a node for each. */
    Error parse(const std::vector<uint8_t> &data, size_t parts);

    /** How many frames there are. */
    size_t frames() const { return _frames.size(); }
    /** A frame's nodes, and the sphere round it; `frame` must be one of them. */
    ///@{
    const std::vector<Node> &nodes(size_t frame) const { return _poses[_frames[frame].pose]; }
    const Sphere &bounds(size_t frame) const { return _frames[frame].bounds; }
    ///@}

private:
    struct Frame {
        size_t pose = 0; // frames that are the same share one
        Sphere bounds;
    };
    std::vector<Frame> _frames;
    std::vector<std::vector<Node>> _poses;
};

/** One face's new look. */
struct SurfaceChange {
    uint32_t part = 0;
    uint32_t face = 0; // from the part's first
    FaceSurface surface;
};

/**
 * A .mod: the faces that change their look in each frame of an animation,
 * and keep it until changed again (docs/engines/legochess/formats/mod.md).
 */
struct SurfaceChanges {
    std::vector<std::vector<SurfaceChange>> frames;

    /** Reads the file, checking the parts and faces against `mesh`. */
    Error parse(const std::vector<uint8_t> &data, const Mesh &mesh);
};

} // namespace reluva::legochess
