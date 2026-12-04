// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::sfc {

/**
 * `shiplist.txt` read as the game reads it
 * (docs/engines/sfc/games/sfc2/formats/shiplist.md): columns found by
 * their headings, names looked up in the game's own lists, and a row left
 * out when its race or class type isn't one the game knows.
 */
struct ShipList {
    /** One of a ship's 25 weapon mounts: how many, which weapon, which arc. */
    struct Mount {
        int32_t count = 0;
        int weapon = -1; ///< in weapons(); -1 for none or a name the game doesn't know
        int arc = -1;    ///< in arcs()
    };

    /** A row the game keeps. A name is its place in the game's list, -1 if not there (never the race or class type: that row is left out). */
    struct Ship {
        int race = -1;      ///< in kRaces
        int hullType = -1;  ///< in kHullTypes
        int classType = -1; ///< in kClassTypes
        int role = -1;      ///< "Special Role", in kRoles
        int turnMode = -1;  ///< in kTurnModes
        std::string className;
        std::string refitBaseClass;
        std::string geometry;
        std::string ui;
        std::string fullName;
        std::string refits;
        float moveCost = 0;
        float shipCost = 0;
        /** Half the file's values, by facing 1-6: fore, right-fore, right-aft, aft, left-aft, left-fore; slot 0 unused. */
        std::array<int32_t, 7> shields{};
        /** Mounts 1-25; slot 0 unused. */
        std::array<Mount, 26> mounts{};
        std::array<int32_t, 4> fighterBays{};
        std::array<std::string, 4> fighterTypes;
        /** R_L_Warp: both the left and the right warp engine. */
        int32_t warp = 0;
        /** Every whole-number column by its heading, each there, missing or not, with its default. */
        std::map<std::string, int32_t, std::less<>> values;

        int32_t value(std::string_view heading) const;
    };

    std::vector<Ship> ships;
    /** Rows after the headings the game leaves out: comments, blank lines and unknown races or class types. */
    size_t skipped = 0;
    /** Headings before End the game doesn't know, so doesn't read. */
    std::vector<std::string> ignored;

    /**
     * @param patched 2.0.3.6 knows three more weapons and two more arcs
     *        than 1.0.
     * @return failure when no heading row ("Race" ... "End") is found.
     */
    Error read(const std::vector<uint8_t> &data, bool patched);

    static const std::array<std::string_view, 18> kRaces;
    static const std::array<std::string_view, 42> kHullTypes;
    static const std::array<std::string_view, 20> kClassTypes;
    static const std::array<std::string_view, 8> kRoles;
    static const std::array<std::string_view, 9> kTurnModes;
    /** The weapon names 1.0 (38) or 2.0.3.6 (41) knows. */
    static std::span<const std::string_view> weapons(bool patched);
    /** The arc names 1.0 (35) or 2.0.3.6 (37) knows. */
    static std::span<const std::string_view> arcs(bool patched);
};

} // namespace reluva::sfc
