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

/** Something in a star system. */
struct SystemBody {
    enum class Kind { kSun, kPlanet, kMoon, kBelt };
    Kind kind = Kind::kPlanet;
    std::string name;
    std::string object;               ///< The `.OBJ` it's drawn as.
    std::array<float, 3> position{};  ///< A sun's isn't used.
    std::array<float, 6> movement{};  ///< Orbit-like, of a meaning not known; not a sun's.
    std::array<uint32_t, 2> values{}; ///< Before and after the position, not known; a sun has the second.
    int parent = -1;                  ///< Of a moon: the planet, in bodies.
};

/** A star system (`.SYS`; docs/engines/stacademy/formats/sys.md). */
struct StarSystem {
    std::string name;
    std::array<uint32_t, 9> place{}; ///< Its `QSS`: quadrant, sector and subsector.
    std::vector<SystemBody> bodies;
};

/** Reads a star system. */
Error readSystem(const uint8_t *data, size_t size, StarSystem &out);

/** A kind's name, for lists. */
const char *bodyKindName(SystemBody::Kind kind);

} // namespace reluva::stacademy
