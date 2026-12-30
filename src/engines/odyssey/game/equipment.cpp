// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/equipment.h"

#include "common/fs.h"

#include <cstdlib>
#include <string>

namespace reluva::odyssey {

const std::array<EquipmentSlot, 9> &equipmentSlots() {
    static const std::array<EquipmentSlot, 9> kSlots{{
        {5, "INV_WEAP_L", "weap_l", 31378, 31378},
        {4, "INV_WEAP_R", "weap_r", 31379, 31379},
        {0, "INV_HEAD", "head", 31375, 41810},
        {7, "INV_ARM_L", "forearm_l", 31376, 41814},
        {8, "INV_ARM_R", "forearm_r", 31377, 41814},
        {1, "INV_BODY", "armor", 31380, 41813},
        {3, "INV_HANDS", "hands", 31383, 41811},
        {9, "INV_IMPLANT", "implant", 31388, 41811},
        {10, "INV_BELT", "belt", 31382, 41812},
    }};
    return kSlots;
}

const EquipmentSlot *equipmentSlot(std::string_view controls) {
    const std::string wanted = fs::toLower(controls);
    for (const EquipmentSlot &s : equipmentSlots())
        if (fs::toLower(s.controls) == wanted)
            return &s;
    return nullptr;
}

bool fitsSlot(std::string_view equipableSlots, int slot) {
    if (equipableSlots.empty() || slot < 0 || slot >= 32)
        return false;
    const std::string digits(equipableSlots);
    const unsigned long bits = std::strtoul(digits.c_str(), nullptr, 16);
    return (bits >> unsigned(slot) & 1u) != 0;
}

} // namespace reluva::odyssey
