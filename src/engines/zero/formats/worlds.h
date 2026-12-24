// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/models.h"

#include <string>
#include <utility>
#include <vector>

namespace reluva::zero {

/** A property's hashed name and its value, in the file's order. */
using Properties = std::vector<std::pair<uint32_t, std::string>>;

/** A class: a kind of soldier, building, prop, weapon. */
struct ObjectClass {
    std::string name;
    std::string base; ///< The kind the program knows it as: "prop", "building".
    Properties properties;

    /** The last value of a property; empty without it. */
    std::string value(std::string_view property) const;
};

/** Reads an "entc", "wpnc", "ordc" or "expc" chunk. */
Error readClass(const UcfbChunk &chunk, ObjectClass &out);

/** Something placed in a map. */
struct WorldObject {
    std::string type; ///< Its class.
    std::string name; ///< Often empty.
    gfx::Mat4 place{};
    Properties properties; ///< Those that differ from its class's.
};

/** A "wrld" chunk: the things a map starts with. */
struct World {
    std::string name;
    std::string terrain; ///< Its "tern", by name.
    std::string sky;     ///< Its "sky_", by name.
    std::vector<WorldObject> objects;
    size_t regions = 0;
    size_t barriers = 0;
    size_t hints = 0;
};

/** Reads a "wrld" chunk; its regions, barriers and hints are only counted. */
Error readWorld(const UcfbChunk &chunk, World &out);

} // namespace reluva::zero
