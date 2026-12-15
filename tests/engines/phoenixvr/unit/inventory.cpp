// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: the inventory's items, the values their
// variables are given, the grid's cells and the clicks on them.

#include "engines/phoenixvr/game/inventory.h"

#include "tests/support/test.h"

#include <string>
#include <tuple>
#include <utility>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

bool is(const std::optional<Inventory::Change> &c, const std::string &variable, float value) {
    return c && c->variable == variable && c->value == value;
}

// The middle of a cell shown.
std::pair<int, int> middle(int slot) {
    const Inventory::Rect r = Inventory::slotRect(slot);
    return {(r.left + r.right) / 2, (r.top + r.bottom) / 2};
}

void testItems() {
    Inventory inv;
    CHECK(is(inv.add("KEY", 3), "KEY", 1));
    CHECK(!inv.add("KEY", 3)); // had already
    CHECK(is(inv.add("SECRET", 4, true), "SECRET", 1));
    CHECK(inv.find("SECRET") && inv.find("SECRET")->state == (Item::kHad | Item::kInvisible));
    CHECK(inv.shown().size() == 1 && inv.find("KEY")->cell == 0);
    CHECK(!inv.take("SECRET")); // not in the grid
    CHECK(is(inv.take("KEY"), "KEY", 2));
    CHECK(inv.held() && inv.held()->name == "KEY");
    CHECK(!inv.use("ROPE", true)); // not the one in the hand
    CHECK(is(inv.use("KEY", true), "KEY", 3));
    CHECK(!inv.held() && inv.shown().empty());
    CHECK(inv.find("KEY")->state == (Item::kHad | Item::kUsedUp));
    CHECK(is(inv.resurrect("KEY"), "KEY", 1));
    CHECK(inv.find("KEY")->state == Item::kHad && inv.find("KEY")->cell == 0);
    CHECK(is(inv.take("KEY"), "KEY", 2));
    CHECK(is(inv.drop(), "KEY", 1));
    CHECK(!inv.held() && !inv.drop());
    CHECK(!inv.rename("KEY", "BENT_KEY")); // only the one in the hand
    inv.take("KEY");
    CHECK(inv.rename("KEY", "BENT_KEY") && inv.held()->name == "BENT_KEY");
    CHECK(is(inv.remove("BENT_KEY"), "BENT_KEY", 3));
    CHECK(!inv.held() && !inv.find("BENT_KEY") && !inv.remove("BENT_KEY"));
}

void testUses() {
    Inventory inv;
    inv.add("W_MATCHES", 1);
    for (int n = 0; n < 2; n++) {
        inv.take("W_MATCHES");
        CHECK(is(inv.use("W_MATCHES", true), "W_MATCHES", 1));
    }
    inv.take("W_MATCHES");
    CHECK(is(inv.use("W_MATCHES", false), "W_MATCHES", 1)); // not counted
    inv.take("W_MATCHES");
    CHECK(is(inv.use("W_MATCHES", true), "W_MATCHES", 3));
    inv.add("WINE_BATON", 2);
    CHECK(inv.find("WINE_BATON")->usesLeft == 2);
}

void testGrid() {
    Inventory inv;
    for (int n = 0; n < 17; n++)
        inv.add("I" + std::to_string(n), n + 1);
    CHECK(inv.find("I16")->cell == 16);
    // A cell freed is the next one filled.
    inv.remove("I2");
    inv.add("NEW", 20);
    CHECK(inv.find("NEW")->cell == 2);
    CHECK(inv.inSlot(14) && inv.inSlot(14)->name == "I14" && !inv.inSlot(15));
    inv.scrollBy(1);
    CHECK(inv.scroll() == 1 && inv.inSlot(0)->name == "I5" && inv.inSlot(11)->name == "I16");
    inv.scrollBy(5); // no further than the last row's showing
    CHECK(inv.scroll() == 1);
    inv.scrollBy(-3);
    CHECK(inv.scroll() == 0);
    // The rows past three gone, so is the scroll.
    inv.scrollBy(1);
    inv.remove("I15");
    inv.remove("I16");
    CHECK(inv.scroll() == 0);
}

void testClicks() {
    CHECK(Inventory::slotAt(134, 122) == 0 && Inventory::slotAt(190, 175) == 0);
    CHECK(Inventory::slotAt(133, 122) == -1 && Inventory::slotAt(491, 300) == -1);
    CHECK(Inventory::slotAt(middle(14).first, middle(14).second) == 14);
    Inventory inv;
    inv.add("KEY", 1);
    inv.add("ROPE", 2);
    auto [x, y] = middle(0);
    CHECK(is(inv.click(x, y), "KEY", 2));
    // Another item's cell: nothing.
    std::tie(x, y) = middle(1);
    CHECK(!inv.click(x, y) && inv.held()->name == "KEY");
    // An empty cell: put there.
    std::tie(x, y) = middle(7);
    CHECK(is(inv.click(x, y), "KEY", 1) && !inv.held() && inv.find("KEY")->cell == 7);
    CHECK(!inv.click(x - 1000, y));
    inv.setLocked(true);
    CHECK(inv.locked() && !inv.click(x, y));
    inv.setLocked(false);
    CHECK(is(inv.click(x, y), "KEY", 2));
    CHECK(is(inv.click(x, y), "KEY", 1) && inv.find("KEY")->cell == 7); // its own cell
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.inventory",
                                        {
                                            {"items", [](const std::filesystem::path &) { testItems(); }},
                                            {"uses", [](const std::filesystem::path &) { testUses(); }},
                                            {"grid", [](const std::filesystem::path &) { testGrid(); }},
                                            {"clicks", [](const std::filesystem::path &) { testClicks(); }},
                                        });
