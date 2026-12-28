// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Crystal Key's saved games as the launcher lists them, from a table
// made here.

#include "engines/ishell/saves.h"

#include "tests/support/test.h"

#include <fstream>

using namespace reluva;
using namespace reluva::ishell;

namespace {

Table table() {
    Table out;
    out.columns = {"tID", "tDesc", "tcurrentQTVR"};
    out.types = {"INTEGER", "STRING", "STRING"};
    out.rows = {{"1", "<Empty>", "0"}, {"2", "By the pond", "plat"}, {"3", "<Empty>", "0"}};
    return out;
}

void testListing(const std::filesystem::path &tmp) {
    const std::filesystem::path folder = tmp / "saves";
    CHECK(savedGames(folder).empty());
    Table saved = table();
    CHECK(!writeTable(saved, folder / "gmsv.tab"));
    std::vector<SavedGameInfo> found = savedGames(folder);
    CHECK(found.size() == 1 && found[0].id == "2" && found[0].label == "Slot 2: By the pond" && found[0].modified > 0);

    // Only the row that changed is newer.
    std::ofstream(folder / "gmsv.tab.times") << "1\t100\n2\t100\n3\t100\n";
    saved.rows[2] = {"3", "The gate", "gate"};
    CHECK(!writeTable(saved, folder / "gmsv.tab"));
    found = savedGames(folder);
    CHECK(found.size() == 2 && found[0].modified == 100 && found[1].id == "3" && found[1].modified > 100);

    // Without the times, as the original leaves its table.
    std::filesystem::remove(folder / "gmsv.tab.times");
    found = savedGames(folder);
    CHECK(found.size() == 2 && found[0].modified == 0);
}

void testDamaged(const std::filesystem::path &tmp) {
    Table saved = table();
    saved.rows[0] = {"7", "Of another row", "plat"};
    saved.rows[2] = {"3", "Nowhere", "moon"};
    CHECK(!writeTable(saved, tmp / "gmsv.tab"));
    CHECK(savedGames(tmp).size() == 1);
    saved.columns[2] = "other";
    CHECK(!writeTable(saved, tmp / "gmsv.tab"));
    CHECK(savedGames(tmp).empty());
    std::ofstream(tmp / "gmsv.tab") << "not a table";
    CHECK(savedGames(tmp).empty());
}

} // namespace

static const reluva::test::Suite kSuite("ishell.unit.saves", {
                                                                 {"listing", testListing},
                                                                 {"damaged", testDamaged},
                                                             });
