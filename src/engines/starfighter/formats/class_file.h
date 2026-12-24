// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <string>
#include <variant>
#include <vector>

namespace reluva::starfighter {

/** A kind of object or weapon in the game (.c3po; docs/engines/starfighter/formats/c3po.md). */
struct ClassFile {
    /** A setting and its value; a float, a whole number, a yes or no, or text. */
    struct Setting {
        std::string name;
        std::variant<float, int32_t, bool, std::string> value;
        /** The value as text. */
        std::string shown() const;
    };
    /** Settings for one of the classes it's made from. */
    struct Level {
        std::string name; ///< the class' name; for a weapon "weapon" or "projectile"
        std::vector<Setting> settings;
    };
    struct Weapon {
        std::string group; ///< what fires together: "lasers", "missiles"...
        std::string name;
        std::string weaponClass;
        std::string mount; ///< the part of the model it fires from
    };
    bool weapon = false; ///< a weapon's, not an object's
    std::string name;
    std::string parent; ///< the class in the program, or another file's
    std::string model;  ///< a .pmdl; empty for none
    std::vector<Level> levels;
    std::vector<Weapon> weapons;
};

/** Fails if it isn't one, is damaged, or has more after its end. */
Error readClassFile(std::span<const uint8_t> data, ClassFile &out);

} // namespace reluva::starfighter
