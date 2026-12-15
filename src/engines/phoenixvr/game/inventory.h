// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The inventory: the things Holmes has, in a grid five across, one of them
// perhaps in his hand. See docs/engines/phoenixvr/games/shmummy/systems/inventory.md.

#include "engines/phoenixvr/formats/save.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::phoenixvr {

/** A thing the scripts give Holmes, by the name of its variable and its sprite. */
struct Item {
    /** The bits of its state (+0xc): 1 had, 3 in the hand, 5 used up, 9 never shown. */
    enum : int {
        kHad = 1,
        kInHand = 2,
        kUsedUp = 4,
        kInvisible = 8,
    };

    std::string name;
    int number = 0; // its line of items.txt, from 1
    int state = 0;
    int usesLeft = 1;
    int cell = -1; // in the grid, row by row five across; -1 when it isn't in it
};

/**
 * The items (0x41e2d0): those shown, each in a cell of the grid, and those
 * not (never shown, or used up); and the one in the hand (0x48e89c).
 * Each change the scripts see is a value given to the item's variable: 1
 * had, 2 in the hand, 3 gone.
 */
class Inventory {
public:
    static constexpr int kColumns = 5;
    static constexpr int kRows = 3; // shown at a time

    /** A value for an item's variable. */
    struct Change {
        std::string variable;
        float value = 0;
    };

    /** A cell's place on the 640 x 480 screen, its edges in it (0x47e348). */
    struct Rect {
        int left;
        int top;
        int right;
        int bottom;
    };

    /**
     * `Add_Item(name, n)`, or `Add_Invisible_Item` (0x41ee40): nothing if
     * it's had already; else had, in the first free cell or, invisible,
     * in none.
     */
    std::optional<Change> add(std::string_view name, int number, bool invisible = false);

    /** `Remove_Item` (0x420820): taken out, from the hand too. */
    std::optional<Change> remove(std::string_view name);

    /** `Take_Item` and a click on its cell (0x420dd0, 0x420f10): an item had into the hand. */
    std::optional<Change> take(std::string_view name);

    /**
     * `Use_Item(name[, consume])` (0x421040): the item in the hand, if it's
     * that, out of it; with `consume`, a use counted, and with none left,
     * used up.
     */
    std::optional<Change> use(std::string_view name, bool consume);

    /** `Drop_Item` (0x4212d0): the item in the hand back. */
    std::optional<Change> drop();

    /** `Resurrect_Item` (0x420a30): an item not shown back in the grid, had. */
    std::optional<Change> resurrect(std::string_view name);

    /** `Name_Item(old, new)` (0x421370): the item in the hand renamed, if it's `old`. */
    bool rename(std::string_view from, std::string_view to);

    /** An item, shown or not, or nullptr. */
    const Item *find(std::string_view name) const;

    /** The item in the hand, or nullptr. */
    const Item *held() const;

    /** The cells shown, from the first row shown (+0x1c0). */
    ///@{
    int scroll() const { return _scroll; }
    void scrollBy(int rows);
    ///@}

    /** Whether there are rows above those shown, and below (0x421f90). */
    ///@{
    bool canScrollUp() const { return _scroll > 0; }
    bool canScrollDown() const { return _scroll + kRows <= lastRow(); }
    ///@}

    /**
     * At a level's load (0x41eb40): the items shown taken out, but for the
     * three kept to the next level (0x41f3ee); those not shown stay.
     */
    void keepAcrossLevels();

    /**
     * The items as a saved game holds them (0x422260): those shown, then the
     * others; the one in the hand put back first, by drop().
     */
    void save(std::vector<SavedItem> &shown, std::vector<SavedItem> &hidden) const;

    /**
     * The items of a saved game in place of these (0x4223a0), the first row
     * shown; a parcel's or another kind's items are read as plain ones.
     */
    void load(const std::vector<SavedItem> &shown, const std::vector<SavedItem> &hidden);

    /** The item in a cell shown (0 to 14), or nullptr. */
    const Item *inSlot(int slot) const;

    /** The cell shown under a point of the screen, edges in, or -1. */
    static int slotAt(int x, int y);
    static Rect slotRect(int slot);

    /**
     * A click on the screen (0x421920): on an item's cell with nothing in
     * the hand, it's taken; with one, on its own cell or an empty one, it's
     * put there.
     */
    std::optional<Change> click(int x, int y);

    /** `Lock()` and `Unlock()` (+0x128): while locked, clicks do nothing. */
    ///@{
    void setLocked(bool locked) { _locked = locked; }
    bool locked() const { return _locked; }
    ///@}

    const std::vector<Item> &shown() const { return _shown; }

private:
    Item *findShown(std::string_view name);
    int freeCell() const;
    int lastRow() const;
    void putBack(Item &item, int cell);

    std::vector<Item> _shown;  // +0x17c
    std::vector<Item> _hidden; // +0x18c
    std::string _held;         // the name of the one in the hand, or ""
    int _scroll = 0;
    bool _locked = false;
};

} // namespace reluva::phoenixvr
