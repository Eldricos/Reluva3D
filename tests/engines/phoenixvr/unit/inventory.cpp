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
    CHECK(is(inv.add("SECRET", 4, Inventory::Added::kInvisible), "SECRET", 1));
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

// A level's end: the three kept, and no item not shown left over to stop the next level's Add_Item.
void testLevelEnd() {
    Inventory inv;
    inv.add("I_BANDAGE", 1);
    inv.add("I_WOOD", 2);
    inv.add("SECRET", 3, Inventory::Added::kInvisible);
    inv.take("I_WOOD");
    inv.use("I_WOOD", true);
    CHECK(!inv.add("I_WOOD", 2));
    inv.keepAcrossLevels();
    CHECK(inv.shown().size() == 1 && inv.find("I_BANDAGE") && !inv.find("I_WOOD") && !inv.find("SECRET"));
    CHECK(is(inv.add("I_WOOD", 2), "I_WOOD", 1));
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

void testSpecial() {
    Inventory inv;
    CHECK(is(inv.add("WINE_STICK", 46), "WINE_STICK", 1) && inv.find("WINE_STICK")->callback == ItemCallback::kStick);
    CHECK(inv.find("WINE_STICK")->combines == 1);
    inv.add("I_BAG", 66);
    CHECK(inv.find("I_BAG")->callback == ItemCallback::kBag && inv.find("I_BAG")->combines == 2);
    inv.add("I_PACKAGE", 38);
    inv.add("KEY", 1);
    CHECK(inv.find("KEY")->callback == ItemCallback::kNone);
    // An old name kept: not shown, used up, 3, naming the first free cell, which the next still takes.
    CHECK(is(inv.add("ST_LAMP", 55, Inventory::Added::kUsedUp), "ST_LAMP", 3));
    CHECK(inv.find("ST_LAMP")->state == (Item::kHad | Item::kUsedUp) && inv.find("ST_LAMP")->cell == 4);
    // A use of one not in the hand.
    inv.add("W_MATCHES", 49);
    CHECK(inv.find("W_MATCHES")->cell == 4);
    CHECK(is(inv.useUp("W_MATCHES"), "W_MATCHES", 1) && inv.find("W_MATCHES")->usesLeft == 2);
    CHECK(is(inv.useUp("KEY"), "KEY", 3) && !inv.shownItem("KEY"));
    inv.shownItem("WINE_STICK")->name = "WINE_TORCH1";
    inv.shownItem("WINE_TORCH1")->frame = 11;

    // Saved with the game's own callbacks' addresses, the parcel of the third kind.
    std::vector<SavedItem> shown;
    std::vector<SavedItem> hidden;
    inv.save(shown, hidden);
    CHECK(shown[0].name == "WINE_TORCH1" && shown[0].frame == 11 && shown[0].callbacks[16] == 0x8f &&
          shown[0].callbacks[17] == 0x17 && shown[0].callbacks[18] == 0x40 && shown[0].callbacks[28] == 0);
    CHECK(shown[1].combines == 2 && shown[2].tag == 3 && shown[2].parts.size() == 5 &&
          shown[2].parts[0].name == "I_RIBBON" && shown[2].parts[0].number == 30);
    CHECK(shown[3].callbacks[16] == 0 && shown[3].callbacks[28] == 0xff);
    Inventory back;
    back.load(shown, hidden);
    CHECK(back.find("WINE_TORCH1")->callback == ItemCallback::kStick && back.find("WINE_TORCH1")->frame == 11);
    CHECK(back.find("I_PACKAGE")->callback == ItemCallback::kPackage);
    CHECK(back.find("W_MATCHES")->callback == ItemCallback::kNone);
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.inventory",
                                        {
                                            {"items", [](const std::filesystem::path &) { testItems(); }},
                                            {"uses", [](const std::filesystem::path &) { testUses(); }},
                                            {"level end", [](const std::filesystem::path &) { testLevelEnd(); }},
                                            {"grid", [](const std::filesystem::path &) { testGrid(); }},
                                            {"clicks", [](const std::filesystem::path &) { testClicks(); }},
                                            {"special items", [](const std::filesystem::path &) { testSpecial(); }},
                                        });
