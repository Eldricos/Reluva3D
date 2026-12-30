// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The slots a creature wears items in, as the equipment screen shows
// them (docs/engines/odyssey/games/kotor/systems/equipment.md).

#include <array>
#include <cstdint>
#include <string_view>

namespace reluva::odyssey {

/** A slot of the equipment screen, by the program's table at 0x74e0f4. */
struct EquipmentSlot {
    int slot;             ///< The scripts' INVENTORY_SLOT_ number
    const char *controls; ///< BTN_ and LBL_ before it name its button and label
    const char *picture;  ///< "i" before it names the empty slot's picture, "id" a droid's
    uint32_t name;        ///< A talk table string
    uint32_t droidName;   ///< The same slot's on a droid
};

/** The nine slots, in the program's table's order. */
const std::array<EquipmentSlot, 9> &equipmentSlots();

/** The slot whose controls' name is `controls`, such as "INV_BODY", without case; null for none. */
const EquipmentSlot *equipmentSlot(std::string_view controls);

/**
 * Whether an item goes in `slot`, by its base item's baseitems.2da
 * equipableslots, a hexadecimal number whose bit 1 << slot is the slot's.
 */
bool fitsSlot(std::string_view equipableSlots, int slot);

} // namespace reluva::odyssey
