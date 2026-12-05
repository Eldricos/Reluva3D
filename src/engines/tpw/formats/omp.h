// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "graphics/gfx3d.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::tpw {

/**
 * A world's placed objects (`scape.omp`, "OBJ_"), as SimCoaster's
 * `Data/levels/arabian/scape.omp`: the world's own sounds and particles,
 * placed in it: the rivers' and the sea's sounds, the Polar Zone's
 * waterfall. See docs/engines/tpw/games/simcoaster/formats/omp.md.
 */
class ObjectMap {
public:
    /** An object placed in the world. */
    struct Object {
        uint32_t kind = 0;     // 1 and 3 sounds (how they differ isn't known), 2 particles
        uint32_t particle = 0; // an effect of Particle/Tp2.plb; 0 for none
        uint32_t sound = 0;    // an effect of global/sound's ambient category; 0 for none
        gfx::Vec3 position{};  // in the models' units, from the park's corner
        float radius = 0;      // in the models' units
        /** Two more numbers, in thousandths as the others: 100 and -100 for most of kind 3; not worked out. */
        float extra[2] = {};
    };

    /** Reads the objects. Fails without "OBJ_", or on a record or name past the end. */
    Error parse(const std::vector<uint8_t> &data);

    const std::vector<Object> &objects() const { return _objects; }
    /** The file names in its INCL chunk, as stored: where the numbers were defined. */
    const std::vector<std::string> &includes() const { return _includes; }

private:
    std::vector<Object> _objects;
    std::vector<std::string> _includes;
};

} // namespace reluva::tpw
