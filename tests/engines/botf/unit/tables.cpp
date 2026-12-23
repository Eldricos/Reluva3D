// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Birth of the Federation's unit tests: the .tdb text tables, the data tables and
// lexicon.dic.

#include "engines/botf/formats/buildings.h"
#include "engines/botf/formats/data_table.h"
#include "engines/botf/formats/lexicon.h"
#include "engines/botf/formats/planet_populations.h"
#include "engines/botf/formats/ship_classes.h"
#include "engines/botf/formats/text_table.h"
#include "engines/botf/game/build_list.h"
#include "engines/botf/game/build_queue.h"
#include "engines/botf/game/production.h"

#include "tests/engines/botf/unit/helpers.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::botf;
using namespace reluva::botf::test;

namespace {

void testTextTable() {
    TextTable table;
    const Bytes data = makeTable({{0x00410008, " Greetings from %1.\n"},
                                  {0x00481307, " %s1 and %2 have formed an alliance.\n"},
                                  {0x00410018, " Gr\xf6\xdf"
                                               "e \x85\n"}});
    CHECK(!table.load(data));
    CHECK(table.entries().size() == 3 && table.longest() == 38);
    CHECK(table.entries()[0].key == 0x00410008 && table.entries()[0].text == " Greetings from %1.\n");
    CHECK(table.find(0x00481307) == &table.entries()[1]);
    CHECK(table.find(0x00410018)->text == " Gr\xc3\xb6\xc3\x9f"
                                          "e \xe2\x80\xa6\n"); // Windows-1252
    CHECK(!table.find(1));
    CHECK(displayText(table.entries()[0].text) == "Greetings from %1.");
    CHECK(displayText("") == "" && displayText(" \n") == "");

    // Damaged tables fail: a count too large, a string past the end, a
    // string without its zero byte.
    Bytes bad = data;
    set32(bad, 0, 1000);
    CHECK(table.load(bad));
    bad = data;
    set32(bad, 16 + 12, 5000);
    CHECK(table.load(bad));
    bad = data;
    bad.pop_back();
    CHECK(table.load(bad));
    CHECK(table.load(Bytes(8, 0)));
    CHECK(!table.load(makeTable({})) && table.entries().empty());
}

// A data table laid out as TableLayout describes: here a u16 count, then
// 12-byte records (a name, a U8 pair, a U32 description offset), and a
// companion file of descriptions.
void testDataTable() {
    using F = FieldType;
    const TableLayout layout = {"test.tbl",
                                "testdesc.tbl",
                                TableLayout::Count::kU16AtStart,
                                2,
                                12,
                                {{"name", 0, F::kText, 6}, {"pair", 6, F::kU8, 2}, {"description", 8, F::kU32}},
                                0,
                                2};
    Bytes data = {2, 0};
    auto record = [&](const char *name, uint8_t a, uint8_t b, uint32_t desc) {
        Bytes r(6, 0xcc); // leftover bytes after the name's zero
        std::memcpy(r.data(), name, std::strlen(name) + 1);
        r.push_back(a);
        r.push_back(b);
        put32(r, desc);
        data.insert(data.end(), r.begin(), r.end());
    };
    record("Farm", 1, 2, 6);
    record("Gr\xf6\xdf", 30, 40, 0);
    const std::string descs("Large\0Small\0", 12);
    DataTable table;
    CHECK(!table.load(layout, data, Bytes(descs.begin(), descs.end())));
    CHECK(table.count() == 2);
    CHECK(table.name(0) == "Farm" && table.name(1) == "Gr\xc3\xb6\xc3\x9f");
    CHECK(table.value(0, layout.fields[1]) == "1 2" && table.value(1, layout.fields[2]) == "0");
    CHECK(table.description(0) == "Small" && table.description(1) == "Large");
    CHECK(table.unknownRanges().empty());

    // Without descriptions, and with fields that leave gaps.
    const TableLayout gaps = {
        "gaps.tbl",
        nullptr,
        TableLayout::Count::kFileSize,
        0,
        8,
        {{"value", 2, F::kU16}, {"real", 4, F::kF32}, {"pair", 2, F::kU16, 3}, {"words", 0, F::kU32, 2}},
        0,
        -1};
    Bytes two(16, 0);
    two[2] = 0x34;
    two[3] = 0x12;
    const float half = 0.5f;
    std::memcpy(&two[4], &half, 4);
    CHECK(!table.load(gaps, two));
    CHECK(table.count() == 2 && table.value(0, gaps.fields[0]) == "4660" && table.value(0, gaps.fields[1]) == "0.5");
    CHECK(table.value(0, gaps.fields[2]) == "4660 0 16128");         // a U16 array: 0x1234, then the float's bytes
    CHECK(table.value(0, gaps.fields[3]) == "305397760 1056964608"); // 0x12340000, 0x3f000000
    CHECK(table.description(0).empty());
    CHECK(table.unknownRanges().empty()); // "words" covers bytes 0-7
    const TableLayout signedPair = {"gaps.tbl", nullptr, TableLayout::Count::kFileSize, 0, 8, {{"pair", 0, F::kS16, 2}},
                                    0,          -1};
    Bytes negative = {0xff, 0xff, 0x07, 0x00, 0, 0, 0, 0};
    CHECK(!table.load(signedPair, negative));
    CHECK(table.value(0, signedPair.fields[0]) == "-1 7");
    const TableLayout signedWord = {"gaps.tbl", nullptr, TableLayout::Count::kFileSize, 0, 8, {{"word", 0, F::kS32}},
                                    -1,         -1};
    CHECK(!table.load(signedWord, Bytes{0xfe, 0xff, 0xff, 0xff, 0, 0, 0, 0}));
    CHECK(table.value(0, signedWord.fields[0]) == "-2");
    CHECK(table.name(0) == "0"); // no name field: the record's number

    // Record names from a fixed list, or from the header (.wtf), as 4-byte strings at 2.
    const TableLayout listed = {"gaps.tbl", nullptr, TableLayout::Count::kFileSize, 0, 4, {}, -1, -1, {"First"}};
    CHECK(!table.load(listed, Bytes(8, 0)));
    CHECK(table.name(0) == "First" && table.name(1) == "1");
    const TableLayout headed = {"gaps.tbl", nullptr, TableLayout::Count::kFileSize, 10, 4, {}, -1, -1, {}, 2, 4};
    Bytes withNames = {9, 9, 'A', 'b', 0, 0, 'C', 'd', 'e', 'f', 1, 2, 3, 4, 5, 6, 7, 8};
    CHECK(!table.load(headed, withNames));
    CHECK(table.count() == 2 && table.name(0) == "Ab" && table.name(1) == "Cdef");
    const TableLayout partial = {"gaps.tbl", nullptr, TableLayout::Count::kFileSize, 0, 8, {{"value", 2, F::kU16}},
                                 0,          -1};
    CHECK(!table.load(partial, two));
    CHECK(table.unknownRanges() == (std::vector<std::pair<uint32_t, uint32_t>>{{0, 2}, {4, 8}}));

    // Counts that don't fit, and sizes that aren't whole records, fail.
    data[0] = 3;
    CHECK(table.load(layout, data));
    CHECK(table.count() == 0);
    CHECK(table.load(gaps, Bytes(12, 0)));

    // Every built-in layout's fields fit inside its records.
    for (const TableLayout &l : tableLayouts())
        for (const Field &f : l.fields)
            CHECK(f.offset + (f.type == F::kText || f.type == F::kU8   ? f.size
                              : f.type == F::kF64                      ? 8u
                              : f.type == F::kU16 || f.type == F::kS16 ? 2u * f.size
                              : f.type == F::kU32 || f.type == F::kS32 ? 4u * f.size
                                                                       : 4u) <=
                  l.recordSize);
}

void testLexicon() {
    Lexicon lex;
    CHECK(!lex.load(makeLexicon({"ADVANCED", "Gro\xdf", ""})));
    CHECK(lex.size() == 3 && lex[0] == "ADVANCED" && lex[1] == "Gro\xc3\x9f" && lex[2].empty() && lex[99].empty());
    Bytes bad = makeLexicon({"a"});
    bad[0] = 0xff; // the table past the end
    CHECK(lex.load(bad));
    CHECK(lex.load(Bytes(2, 0)));
}

// planspac.bin: a row of 40 bytes for each planet type and size, the key
// big-endian, then nine values by growth level * 3 + energy level.
Bytes makePlanspac(const std::vector<std::pair<std::pair<uint8_t, uint8_t>, std::array<uint32_t, 9>>> &rows) {
    Bytes b;
    for (const auto &[key, values] : rows) {
        for (const uint8_t v : {key.first, key.second, uint8_t(0), uint8_t(0)})
            b.push_back(v);
        for (const uint32_t v : values)
            put32(b, v);
    }
    return b;
}

void testPlanetPopulations() {
    PlanetPopulations p;
    CHECK(!p.load(makePlanspac(
        {{{6, 2}, {120, 125, 130, 130, 130, 130, 135, 135, 140}}, {{7, 0}, {15, 15, 20, 20, 20, 25, 25, 25, 30}}})));
    // Earth: terran, large, much growth and energy; Mercury: volcanic,
    // small, much growth and some energy.
    CHECK(p.maxPopulation(6, 2, 2, 2) == 140 && p.maxPopulation(7, 0, 2, 1) == 25 &&
          p.maxPopulation(6, 2, 0, 0) == 120);
    // No row for gas giants.
    CHECK(p.maxPopulation(3, 2, 0, 0) == 0);
    CHECK(bonusLevel(0) == 0 && bonusLevel(310) == 1 && bonusLevel(620) == 2);
    // A size that isn't rows of 40 bytes.
    CHECK(p.load(Bytes(41, 0)));
}

void testBuildings() {
    const auto files = systemAssets();
    Buildings b;
    CHECK(!b.load(files.at("edifice.bst")));
    const BuildingKind *farm = b.find(145);
    CHECK(farm && farm->number == 145 && farm->name == "Type 2 Automated Farm" &&
          farm->plural == "Type 2 Automated Farms" && farm->picture == "g" && farm->outputType == 0 &&
          farm->output[1] == 30);
    CHECK(b.find(54) && b.find(54)->energyCost == 25);
    CHECK(!b.find(173) && !b.find(-1));
    // A table of records past the file's end.
    Bytes cut = files.at("edifice.bst");
    cut.resize(cut.size() - 4);
    CHECK(b.load(cut));
    // edifbnft.bst: where the offsets start, the strings, the offsets.
    Bytes benefits;
    put32(benefits, 17);
    for (const char c : std::string(" Food\0% food\0", 13))
        benefits.push_back(uint8_t(c));
    put32(benefits, 4);
    put32(benefits, 10);
    CHECK(!b.loadBenefits(benefits) && b.benefit(0) == " Food" && b.benefit(1) == "% food" && b.benefit(2).empty());
    set32(benefits, 21, 17);
    CHECK(b.loadBenefits(benefits) && b.benefit(0).empty());
    PlanetBonuses p;
    CHECK(!p.load(files.at("planboni.bin")));
    CHECK(p.bonus(7, 1, 2, 2) == 15 && p.bonus(6, 2, 2, 2) == 3 && p.bonus(3, 2, 0, 0) == 0);
    CHECK(PlanetBonuses::energyBonus(7) && PlanetBonuses::energyBonus(2) && !PlanetBonuses::energyBonus(6));
}

void testBuildList() {
    const auto files = systemAssets();
    Buildings buildings;
    ShipClasses ships;
    CHECK(!buildings.load(files.at("edifice.bst")) && !ships.load(files.at("shiplist.sst"), files.at("shiptech.sst")));
    const ShipClass *colony = ships.find(0);
    CHECK(colony && colony->name == "Colony Ship" && colony->className == "Edward" && colony->model == "h" &&
          colony->role == ShipRole::kColonyShip && colony->race == 1 && colony->buildCost == 1210 &&
          colony->maintenance == 23 && colony->hitPoints == 55 && colony->shields == 70 && colony->range == 1 &&
          colony->speed == 1 && colony->upgradeOf == -1 && colony->levels[0] == 1);
    CHECK(ships.find(2) && ships.find(2)->upgradeOf == 1 && !ships.find(5));
    ShipClasses cut;
    CHECK(bool(cut.load(Bytes(287, 0), {})));
    const BuildingKind *farm = buildings.find(145);
    CHECK(farm && farm->upgradeOf == 144 && farm->level == 2 && farm->group == 1 && farm->buildCost == 165 &&
          farm->populationCost == 10 && farm->raceBarred == 29 && farm->status == kAnySystem &&
          farm->planet == kNoPlanet && buildings.find(134)->upgradeOf == -1);
    // Sol: more of its Type 2 buildings, in the lines' order, then Martial
    // Law; not the shipyard or refinery it has, the Basic Shipyard its own
    // replaces, Wind Turbines without a barren planet, or trade goods.
    SavedGame g = solGame();
    g.galaxy.systems[0].mainBuildings = {145, 163, 135, 154, 172};
    auto names = [&](const std::vector<BuildChoice> &list) {
        std::vector<std::string> out;
        for (const BuildChoice &c : list)
            out.push_back((c.upgrading ? "up " : "") + (c.ship ? c.ship->name : c.building->name));
        return out;
    };
    std::vector<BuildChoice> list = buildableStructures(g, 0, buildings);
    CHECK(names(list) ==
          (std::vector<std::string>{"Type 2 Automated Farm", "Type 2 Mass Replicator", "Type 2 Plasma Reactor",
                                    "Type 2 Databank", "Type 2 University", "Martial Law"}));
    CHECK(list[1].cost == 270 && list[5].cost == 0);
    CHECK(buildTurns(165, 234) == 1 && buildTurns(270, 234) == 2 && buildTurns(0, 234) == 5 &&
          buildTurns(210, 5) == 42 && buildTurns(10, 0) == 10);
    // A colony with two Type 1 farms and a barren planet: their upgrade,
    // for both, first; each line's Type 1 building; then the shipyard and
    // Wind Turbines by name.
    SavedSystem &s = g.galaxy.systems[0];
    s.mainBuildings = {144, -1, -1, -1, -1};
    s.buildings = {{144, 2, 0}};
    SavedPlanet barren;
    barren.type = 1;
    s.planets.push_back(barren);
    list = buildableStructures(g, 0, buildings);
    CHECK(names(list) ==
          (std::vector<std::string>{"up Type 2 Automated Farm", "Type 1 Automated Farm", "Type 1 Mass Replicator",
                                    "Type 1 Plasma Reactor", "Type 1 Databank", "Type 1 University", "Martial Law",
                                    "Starfleet Shipyard", "Wind Turbines"}));
    CHECK(list[0].count == 2 && list[0].upgrading == buildings.find(144) && list[0].cost == 210);
    // The refinery needs dilithium in the system.
    s.dilithium = 5;
    CHECK(names(buildableStructures(g, 0, buildings)).size() == 10);
    // No shipyard, no ships.
    CHECK(buildableShips(g, 0, buildings, ships).empty());
    // Sol's: the Federation's known classes but the outpost, by name; the
    // destroyer stays until its successor is known.
    g = solGame();
    CHECK(names(buildableShips(g, 0, buildings, ships)) == (std::vector<std::string>{"Colony Ship", "Destroyer"}));
    g.technology[1].levels.fill(3);
    CHECK(names(buildableShips(g, 0, buildings, ships)) == (std::vector<std::string>{"Colony Ship", "Destroyer II"}));
    // A system no empire holds builds nothing.
    g.galaxy.systems[0].controllingRace = -1;
    CHECK(buildableStructures(g, 0, buildings).empty() && buildableShips(g, 0, buildings, ships).empty());
}

void testProduction() {
    const auto files = systemAssets();
    Buildings buildings;
    PlanetBonuses bonuses;
    CHECK(!buildings.load(files.at("edifice.bst")) && !bonuses.load(files.at("planboni.bin")));
    // Sol at the first turn, as the game shows it: its rows' buildings, the
    // manned ones, and what they make with the 4% and the planets'.
    SavedGame g = solGame();
    SystemProduction p = systemProduction(g, 0, buildings, bonuses);
    const auto line = [&](WorkLine l) { return p.lines[size_t(l)]; };
    CHECK(line(WorkLine::kFood).built == 10 && line(WorkLine::kFood).manned == 10 &&
          line(WorkLine::kFood).output == 357);
    CHECK(line(WorkLine::kIndustry).output == 234 && p.industry == 234);
    CHECK(line(WorkLine::kEnergy).built == 4 && line(WorkLine::kEnergy).output == 265);
    CHECK(line(WorkLine::kIntelligence).built == 2 && line(WorkLine::kIntelligence).manned == 0 &&
          line(WorkLine::kIntelligence).output == 0);
    CHECK(line(WorkLine::kResearch).manned == 2 && line(WorkLine::kResearch).output == 34);
    CHECK(p.foodEaten == 310 && p.energyUsed == 55 && p.credits == 86 && p.workers == 31 && p.idle == 0);
    CHECK(line(WorkLine::kFood).kind && line(WorkLine::kFood).kind->number == 145);
    // Without buildings, 5 industry all the same.
    g.galaxy.systems[0].buildings.clear();
    p = systemProduction(g, 0, buildings, bonuses);
    CHECK(!line(WorkLine::kIndustry).kind && line(WorkLine::kIndustry).output == 0 && p.industry == 5);
    CHECK(p.idle == 31);
    // After a turn, the save's figures: Xerxes', its 5 industry not its
    // row's, with no factories.
    g.summary.turn = 10;
    g.galaxy.systems[0].food = 26;
    g.galaxy.systems[0].industry = 5;
    g.galaxy.systems[0].taxes = 3;
    p = systemProduction(g, 0, buildings, bonuses);
    CHECK(line(WorkLine::kFood).output == 26 && line(WorkLine::kIndustry).output == 0 && p.industry == 5 &&
          p.credits == 3);
    // A system that isn't one.
    p = systemProduction(g, 1, buildings, bonuses);
    CHECK(!line(WorkLine::kFood).kind && p.workers == 0);
}

void testBuildQueue() {
    SavedGame g = solGame();
    g.summary.empire = 1;
    SavedSystem &sol = g.galaxy.systems[0];
    sol.buying = true;
    // The Federation's economy order for Sol, and another empire's.
    SavedOrder order;
    order.race = 1;
    order.system = 0;
    order.buy = 1;
    order.buildOrder = 5;
    g.orders = {order, order};
    g.orders[1].race = 2;
    // A building in place of trade goods: built now, not bought.
    CHECK(queueBuild(g, 0, {1, 145, 0, 7}));
    CHECK((sol.queue == std::vector<QueuedBuild>{{1, 145, 0, 1}}) && sol.buildOrder == 1 && sol.building == 145);
    CHECK(!sol.buying && g.orders[0].buy == 0 && g.orders[0].buildOrder == 1 && g.orders[0].building == 145);
    CHECK(g.orders[0].ship == -1 && g.orders[1].buildOrder == 5 && g.orders[1].buy == 1);
    // More of the last one is one item; four items fill it.
    CHECK(queueBuild(g, 0, {1, 145}) && sol.queue.size() == 1 && sol.queue[0].count == 2);
    CHECK(queueBuild(g, 0, {3, 0, 2}) && queueBuild(g, 0, {1, 163}) && queueBuild(g, 0, {3, 0, 2}));
    CHECK(!queueBuild(g, 0, {1, 135}) && sol.queue.size() == 4);
    CHECK(queueBuild(g, 0, {3, 0, 2}) && sol.queue[3].count == 2);
    // Trade goods aren't added to a queue of other things.
    CHECK(!queueBuild(g, 0, {5}) && sol.queue.size() == 4);
    // Taking the first off builds the next: the ship.
    CHECK(unqueueBuild(g, 0, 0) && sol.buildOrder == 3 && sol.ship == 2 && sol.building == 145);
    CHECK(g.orders[0].buildOrder == 3 && g.orders[0].ship == 2 && g.orders[0].building == -1);
    CHECK(unqueueBuild(g, 0, 2) && sol.queue.size() == 2 && sol.buildOrder == 3);
    CHECK(!unqueueBuild(g, 0, 2) && !unqueueBuild(g, 0, -1) && !unqueueBuild(g, 1, 0) && !queueBuild(g, 1, {1, 145}));
    CHECK(unqueueBuild(g, 0, 0) && unqueueBuild(g, 0, 0));
    CHECK((sol.queue == std::vector<QueuedBuild>{{5}}) && sol.buildOrder == 5 && g.orders[0].buildOrder == 5);
    CHECK(!unqueueBuild(g, 0, 0));
}

} // namespace

static const reluva::test::Suite
    kSuite("botf.unit.tables",
           {
               {"text tables", [](const std::filesystem::path &) { testTextTable(); }},
               {"data tables", [](const std::filesystem::path &) { testDataTable(); }},
               {"lexicon", [](const std::filesystem::path &) { testLexicon(); }},
               {"planet populations", [](const std::filesystem::path &) { testPlanetPopulations(); }},
               {"buildings", [](const std::filesystem::path &) { testBuildings(); }},
               {"production", [](const std::filesystem::path &) { testProduction(); }},
               {"build list", [](const std::filesystem::path &) { testBuildList(); }},
               {"build queue", [](const std::filesystem::path &) { testBuildQueue(); }},
           });
