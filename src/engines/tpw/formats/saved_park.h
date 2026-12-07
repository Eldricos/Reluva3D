// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::tpw {

/**
 * A saved park (`.TPWS`), as SimCoaster's `Data/PreBuilt/prebuilt.TPWS`:
 * a header, then the park's state, deflated. Of the state only the park's
 * grid of cells is read (each cell's kind, its attribute map's tile, what's
 * built on it and how it's drawn), where its objects and people are, the
 * bank's money, and when the park last built and hired. See docs/engines/tpw/games/simcoaster/formats/tpws.md.
 */
class SavedPark {
public:
    /** The grid's cells a side. */
    static constexpr int kSide = 128;

    /** What's built on a cell, by the save. */
    enum class Built : uint8_t { kNothing = 0, kPath = 1, kQueue = 2 };

    /** A cell of the grid: what's known of its record. */
    struct Cell {
        uint8_t kind = 0;  // 3, or 7 for the cells with an extra entry
        uint8_t flags = 0; // the kind's high byte, not worked out
        uint8_t tile = 0;  // the world's attribute map's tile, as base.map has it
        Built built = Built::kNothing;
        /**
         * What fills it: 1 path, 3 a queue, 4 an object, 8 an obstacle, 9 and 10 an attraction's entrance and
         * exit, 0 nothing.
         */
        uint8_t fill = 0;
        /** The piece it's drawn as: on a queue, 2 straight, 4 a bend, 5 where it meets the path. */
        uint8_t piece = 0;
        uint16_t angle = 0; // the piece turned, in degrees
    };

    /** What a cell's fill says. */
    ///@{
    static constexpr uint8_t kFillObject = 4;
    static constexpr uint8_t kFillObstacle = 8;
    static constexpr uint8_t kFillEntrance = 9;
    static constexpr uint8_t kFillExit = 10;
    ///@}

    /**
     * An object placed in the park: a ride, a shop, a feature, an
     * obstacle, by its number (its settings' `Info.Id`).
     */
    struct Object {
        uint16_t id = 0;
        /** Its first cell's middle, in cells: the corner its model is laid from, plus a half. */
        float x = 0;
        float y = 0;
        uint32_t angle = 0; // degrees
        /** Whether it's in the park: the game's own fixed items and spare objects are kept at (0.5, 0.5). */
        bool placed() const { return x != 0.5f || y != 0.5f; }
    };

    /** Who a person is, by their record's tag. */
    enum class Role : uint8_t { kVisitor, kHandyman, kMechanic, kGuard, kEntertainer, kScientist, kGardener };

    /** Someone in the park: a visitor or one of the staff. */
    struct Person {
        Role role = Role::kVisitor;
        /** Where they stand, in cells. */
        float x = 0;
        float y = 0;
        /** A member of staff's name, from their kind's names table; empty for a visitor. */
        std::string name;
    };

    /**
     * Reads the save: its version, the state inflated, and the grid found
     * in it. Fails without the state's chunk, on a stream that won't
     * inflate to its size, or without the grid.
     */
    Error parse(const std::vector<uint8_t> &data);

    /** The version it was saved by: "Beta_21". */
    const std::string &version() const { return _version; }
    /** The state, inflated. */
    const std::vector<uint8_t> &state() const { return _state; }
    /** Cell (x, y), as the park's settings number them; both 0 to kSide − 1. */
    const Cell &cell(int x, int y) const { return _cells[size_t(y) * kSide + size_t(x)]; }
    /** The objects, in the save's order. */
    const std::vector<Object> &objects() const { return _objects; }
    /** The people, in the save's order. */
    const std::vector<Person> &people() const { return _people; }
    /**
     * When the park last built something, as that object's record has it:
     * milliseconds since 1 January 2000, the day its games begin; none
     * without the park's record. Not the park's date, which can be days on.
     */
    std::optional<int64_t> lastBuilt() const { return _lastBuilt; }
    /** When the park last hired one of its staff, likewise; 0, its first day, if it never has. */
    std::optional<int64_t> lastHired() const { return _lastHired; }
    /** The park's money, as the bank has it; none without the bank's record. */
    std::optional<int32_t> cash() const { return _cash; }
    /** The admission fee, likewise. */
    std::optional<int32_t> admission() const { return _admission; }
    /** The park's date, in days since 1 January 2000; none without the clock's record. */
    std::optional<int32_t> day() const { return _day; }

private:
    std::string _version;
    std::vector<uint8_t> _state;
    std::vector<Cell> _cells;
    std::vector<Object> _objects;
    std::vector<Person> _people;
    std::optional<int32_t> _cash;
    std::optional<int32_t> _admission;
    std::optional<int32_t> _day;
    std::optional<int64_t> _lastBuilt;
    std::optional<int64_t> _lastHired;
};

} // namespace reluva::tpw
