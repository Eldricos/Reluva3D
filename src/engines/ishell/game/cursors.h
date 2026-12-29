// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/cursor.h"

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>

namespace reluva::ishell {

/** The pointers a title's elements name, from the pictures in its Scripts folder,
 * and those over a scene (Panorama::pointer()), drawn here. */
class Cursors {
public:
    /** Reads both pictures, each found by its name from the game's folder; those of one that can't be read are left out. */
    void load(const std::function<std::optional<std::filesystem::path>(const std::string &)> &find);
    /**
     * One by its name ("oArrowCursor"), as it is at a time in milliseconds,
     * for those that move; null for one there's no picture of.
     */
    const Cursor *find(const std::string &name, double now) const;

private:
    std::map<std::string, std::vector<Cursor>> _cursors;
};

} // namespace reluva::ishell
