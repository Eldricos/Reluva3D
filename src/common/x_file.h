// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// DirectX's model files (.x), as text or binary: their objects, each with
// its numbers, strings and what's in it, from the DirectX 5 documentation's
// description. See docs/common/x-files.md.

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace reluva::xfile {

/** A data object: a Mesh, a Frame, a Material... */
struct Object {
    /** One in it, or a reference to one: `object` null if nothing before it in the file has the name. */
    struct Part {
        std::shared_ptr<Object> object;
        std::string name;
        bool reference = false;
    };
    std::string type;            // its template's name
    std::string name;            // empty for one without
    std::vector<double> numbers; // its members' in order, whatever their types, the arrays' counts among them
    std::vector<std::string> strings;
    std::vector<Part> parts;

    /** The first in it of a type, by reference or not; null if there's none. */
    const Object *find(const std::string &partType) const;
};

/**
 * Reads a whole file's objects, those not in another. Templates are passed
 * over: the objects are read by their form alone, so files that define
 * their own read too, and ones careless of their commas and semicolons.
 * @return An error for a compressed file, or one that isn't whole.
 */
Error read(const uint8_t *data, size_t size, std::vector<std::shared_ptr<Object>> &objects);

} // namespace reluva::xfile
