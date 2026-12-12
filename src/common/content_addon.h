// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/**
 * Content the player put in a game's own folder, which the game reads
 * there but didn't ship with: an add-on. The engine finds them
 * (MetaEngine::addOnsIn); under a mod profile it leaves them out, and a
 * profile plays one only as a mod made from a copy of it
 * (takeContentAddOn).
 */
struct ContentAddOn {
    /** Its name as the player knows it, a file's name; the mod's name too. */
    std::string name;
    /** Its files, each copied to the top of the mod's folder under its own name. */
    std::vector<std::filesystem::path> files;
    bool operator==(const ContentAddOn &) const = default;
};

/**
 * The folder of `store` that holds a copy of `addOn`: the same files,
 * by name and bytes, and nothing else but its manifest. Empty if none
 * does, or if `addOn`'s files can't be read.
 */
std::filesystem::path findContentAddOn(const std::filesystem::path &store, const ContentAddOn &addOn);

/**
 * Copy `addOn` into a new folder of `store` as a mod named after it,
 * unless a folder there holds it already (findContentAddOn). Each copy
 * is checked against its original; the originals are left as they are.
 * Nothing is left in `store` on failure.
 * @param folder The folder holding it.
 */
Error takeContentAddOn(const std::filesystem::path &store, const ContentAddOn &addOn, std::filesystem::path &folder);

} // namespace reluva
