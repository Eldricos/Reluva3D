// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Where the champions and the questions asked are read from and written to
// (docs/engines/familyfeud/systems/champions.md).

#include "engines/familyfeud/record_files.h"
#include "tests/engines/familyfeud/install.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

void testRecordFiles(const std::filesystem::path &tmp) {
    const auto game = tmp / "game";
    const auto saves = tmp / "saves" / "one";
    const RecordFiles files(game, saves);
    test::makeFamilyFeud(game);
    CHECK(files.load().champions.empty());

    // What's in the game's folder is where it starts from, and stays as it is.
    test::makeFamilyFeud(game, true);
    std::vector<uint8_t> before;
    CHECK(readFile(game / "flags.ff", before));
    Records records = files.load();
    CHECK(records.champions.size() == 1 && records.champions[0].name == "SMITH");
    CHECK(records.champions[0].winnings == 10000);
    records.asked = {};
    records.asked.rounds[3][1] = 1;
    files.saveAsked(records);
    std::vector<uint8_t> after;
    CHECK(readFile(game / "flags.ff", after) && after == before);
    CHECK(files.load().asked.rounds[3][1] == 1);
    CHECK(files.load().champions.size() == 1);

    // Nor do its champions come back once the last has lost.
    records.champions = {{"NEW", 20000}, {"SMITH", 10000}};
    files.saveChampions(records);
    CHECK(files.load().champions.size() == 2 && files.load().champions[0].name == "NEW");
    records.champions.clear();
    files.saveChampions(records);
    CHECK(files.load().champions.empty() && files.load().asked.rounds[3][1] == 1);

    // Nowhere to write them is no reason not to play.
    RecordFiles(game, {}).saveAsked(records);
    writeFile(tmp / "file", {1});
    RecordFiles(game, tmp / "file").saveAsked(records);
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.record_files", {{"champions and questions asked", testRecordFiles}});
