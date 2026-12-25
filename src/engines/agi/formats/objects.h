// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::agi {

/** The file the inventory is in. */
constexpr const char *kObjectsName = "object";

/** An item's room when the player is carrying it. */
constexpr uint8_t kCarried = 0xff;

/** Something the player can carry. */
struct Item {
    std::string name;
    uint8_t room = 0; ///< Where it is, or kCarried.
};

/** What `object` holds: the inventory, and how many figures a room may have. */
struct ObjectList {
    std::vector<Item> items;
    int figures = 0; ///< How many objects can be on the screen, the player's among them.
    size_t size = 0; ///< Bytes read, to the end of the last name.
};

/**
 * Reads `object`, unscrambling it.
 * @return An error if a part of it is past its end.
 */
Error parseObjects(std::span<const uint8_t> file, ObjectList &out);

/**
 * Reads the items from the list as it is in memory and in saved games:
 * unscrambled, and without the file's first three bytes.
 * @param end When given, where the last name ends.
 * @return An error if a part of it is past its end.
 */
Error parseItems(std::span<const uint8_t> list, std::vector<Item> &out, size_t *end = nullptr);

} // namespace reluva::agi
