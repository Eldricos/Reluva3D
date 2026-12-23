// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Birth of the Federation's unit tests: writing alt.res archives and saved
// games, and the LZSS and checks that takes.

#include "common/bytes.h"
#include "engines/botf/formats/alt_res.h"
#include "engines/botf/formats/save_game.h"
#include "engines/botf/formats/save_writer.h"
#include "engines/botf/game/game_state.h"

#include "tests/engines/botf/unit/helpers.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::botf;
using namespace reluva::botf::test;

namespace {

Bytes slurp(const std::filesystem::path &p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

void testCompression() {
    // Repeats, a run, text and every byte value: each reads back the same,
    // whatever the window starts filled with.
    Bytes mixed;
    for (int i = 0; i < 3000; ++i)
        mixed.push_back(uint8_t(i % 7 == 0 ? i * 37 : 'a' + i % 5));
    const std::string words = "Sol Sol Sol Earth Mars Venus Sol Earth";
    for (const Bytes &raw : {mixed, Bytes(5000, 0x20), Bytes(words.begin(), words.end()), Bytes{8}, Bytes{}}) {
        const Bytes packed = compressLzss(raw.data(), raw.size());
        Bytes zeros;
        Bytes spaces;
        CHECK(!decompressLzss(packed.data(), packed.size(), raw.size(), zeros) && zeros == raw);
        CHECK(!decompressLzss(packed.data(), packed.size(), raw.size(), spaces, nullptr, 0x20) && spaces == raw);
    }
    // 5,000 spaces: 17 bytes to a reference, two bytes and a bit each.
    CHECK(compressLzss(Bytes(5000, 0x20).data(), 5000).size() < 700);
}

void testChecks() {
    // As the game's own saves store and check these: version's 8, four
    // zeros, a count of 2, a province's system number.
    const Bytes version = {0x01, 0x08};
    const Bytes zeros = {0x01, 0x00, 0x10, 0x01};
    const Bytes two = {0x03, 0x02, 0x00, 0x00, 0x02};
    const Bytes system = {0x03, 0x2A, 0x00};
    CHECK(altResCheck(version.data(), version.size()) == 0x0108);
    CHECK(altResCheck(zeros.data(), zeros.size()) == 0x2330);
    CHECK(altResCheck(two.data(), two.size()) == 0x3F30);
    CHECK(altResCheck(system.data(), system.size()) == 0x1A63);
    CHECK(altResCheck(nullptr, 0) == 0);
}

void testWriteAltRes(const std::filesystem::path &tmp) {
    const std::string text = "Romulus";
    const Bytes raw(text.begin(), text.end());
    AltResFile first{"first", compressLzss(raw.data(), raw.size()), uint32_t(raw.size())};
    first.check = altResCheck(first.stored.data(), first.stored.size());
    const std::vector<AltResFile> files = {first, {"empty", {}, 0, 1, 0, true}, {"placed", {}, 0, 1, 0, false}};
    CHECK(!writeAltRes(tmp / "out.res", "game3.sav", files));
    // Padded to the header and a whole 16 KB block.
    CHECK(std::filesystem::file_size(tmp / "out.res") == 24 + 16384);
    AltResArchive a;
    CHECK(!a.open(tmp / "out.res") && a.name() == "game3.sav" && a.entries().size() == 3);
    Bytes back;
    CHECK(!a.read("first", back) && back == raw);
    CHECK(a.entries()[0].offset == 24 && a.entries()[0].check == first.check && a.entries()[2].index == 2);
    // An empty file at 0, or where it would be.
    CHECK(a.entries()[1].offset == 0 && a.entries()[2].offset == 24 + first.stored.size());
    // Names too long for the header or the directory aren't written.
    CHECK(bool(writeAltRes(tmp / "x.res", "a name of sixteen", files)));
    CHECK(bool(writeAltRes(tmp / "x.res", "x", {{"a file name of 16", {}, 0}})));
}

void testSaveFiles(const std::filesystem::path &tmp) {
    writeFile(tmp / "game0.sav", makeFullSave());
    SaveFiles files;
    CHECK(!files.open(tmp / "game0.sav") && files.name() == "game0.sav" && files.has("systinfo"));
    // result.lst stays in its chunks, not decoded.
    CHECK(files.has("result.lst") && !files.file("result.lst") && files.file("empsInfo"));
    // Written unchanged, then read and written again: the same bytes.
    CHECK(!files.write(tmp / "once.sav"));
    SaveFiles again;
    CHECK(!again.open(tmp / "once.sav") && !again.write(tmp / "twice.sav"));
    CHECK(slurp(tmp / "once.sav") == slurp(tmp / "twice.sav"));
    AltResArchive a;
    Bytes stored;
    CHECK(!a.open(tmp / "once.sav") && !a.readStored(a.entries().back(), stored) && stored == resultList());
    // A file changed is compressed again, with its check.
    (*files.file("empsInfo"))[0] = 'C';
    files.add("provInfo4") = {1, 0, 0, 0, 0, 0};
    CHECK(!files.write(tmp / "changed.sav"));
    std::array<SavedEmpire, 5> empires;
    CHECK(!readSavedEmpires(tmp / "changed.sav", empires) && empires[0].name == "C");
    CHECK(empires[4].systems == std::vector<int>{0});
    CHECK(!a.open(tmp / "changed.sav"));
    for (const AltResArchive::Entry &e : a.entries())
        if (e.name == "empsInfo") {
            CHECK(!a.readStored(e, stored) && e.check == altResCheck(stored.data(), stored.size()));
        }
}

void testWriteSavedGame(const std::filesystem::path &tmp) {
    writeFile(tmp / "game0.sav", makeFullSave());
    GameState state;
    CHECK(!GameState::load(tmp / "game0.sav", state));
    SavedGame &g = state.data();
    g.summary.description = "Caf\xc3\xa9";
    g.summary.turn = 4;
    g.galaxy.sectors[2].claims = 0x10;
    g.galaxy.sectors[2].revealed = 0x12;
    SavedSystem &romulus = g.galaxy.systems[0];
    romulus.population = 360;
    romulus.maxPopulation = 340;
    romulus.controllingRace = -1;
    romulus.buying = false;
    romulus.planets[0].name = "Remus";
    romulus.planets[0].terraformDone = 120;
    romulus.buildings[0].count = 4;
    romulus.buildings.push_back({30, 1, 1});
    // The queue as read, then a ship after the databank; and the
    // system's economy order building the ship.
    CHECK((romulus.queue == std::vector<QueuedBuild>{{1, 154, 0, 1}}));
    romulus.queue.push_back({3, 0, 30, 2});
    CHECK(g.orders.size() == 1 && g.orders[0].system == 0 && g.orders[0].building == 154);
    g.orders[0].buildOrder = 3;
    g.orders[0].building = -1;
    g.orders[0].ship = 30;
    g.galaxy.stellarObjects[0].name = "Nebula C2";
    g.empires[4].credits = 900;
    g.empires[4].territoryAccess[1] = true;
    g.empires[4].systems = {0};
    g.ships[0].name = "IRW Valdore";
    g.ships[0].experience = 50;
    g.taskForces[0].destinationX = 2;
    g.taskForces[0].destinationY = 1;
    CHECK(!state.save(tmp / "game5.sav"));
    // Padded as the game's.
    CHECK((std::filesystem::file_size(tmp / "game5.sav") - 24) % 16384 == 0);
    SavedGame b;
    CHECK(!readSavedGame(tmp / "game5.sav", b));
    CHECK(b.summary.name == "game5.sav" && b.summary.description == "Caf\xc3\xa9" && b.summary.turn == 4);
    CHECK(b.summary.galaxyShape == 2 && b.summary.galaxySize == 1);
    CHECK(b.summary.empire == 4 && b.galaxy.sectors[2].claims == 0x10 && b.galaxy.sectors[2].revealed == 0x12);
    const SavedSystem &r = b.galaxy.systems[0];
    CHECK(r.name == "Romulus" && r.population == 360 && r.maxPopulation == 340 && r.controllingRace == -1);
    CHECK(!r.buying && r.planets[0].name == "Remus" && r.planets[0].terraformDone == 120);
    CHECK(r.buildings.size() == 2 && r.buildings[0].count == 4 && r.buildings[1].building == 30);
    CHECK((r.queue == std::vector<QueuedBuild>{{1, 154, 0, 1}, {3, 0, 30, 2}}));
    CHECK(b.orders.size() == 1 && b.orders[0].buildOrder == 3 && b.orders[0].building == -1 && b.orders[0].ship == 30);
    CHECK(b.galaxy.stellarObjects[0].name == "Nebula C2");
    CHECK(b.empires[4].credits == 900 && b.empires[4].territoryAccess[1] &&
          b.empires[4].systems == g.empires[4].systems);
    CHECK(b.ships[0].name == "IRW Valdore" && b.ships[0].experience == 50);
    CHECK(b.taskForces[0].destinationX == 2 && b.taskForces[0].destinationY == 1);
    // The credits as the turn began move with them; the planet's new name
    // ends in a line break, as its old one did.
    SaveFiles written;
    CHECK(!written.open(tmp / "game5.sav"));
    const std::vector<uint8_t> &emps = *written.file("empsInfo");
    CHECK(readLE32(&emps[4 * 444 + 0x98]) == 1000);
    const std::vector<uint8_t> &systems = *written.file("systInfo");
    CHECK(std::string(systems.begin() + 0x328, systems.begin() + 0x328 + 7) == std::string("Remus\n\0", 7));
    // The queue's word after its count, not read, is kept; no building is
    // 0x7FFF in an order.
    const size_t queue = systems.size() - 108;
    CHECK(readLE32(&systems[queue + 96]) == 2 && readLE32(&systems[queue + 100]) == 1);
    CHECK(readLE32(&systems[queue + 24]) == 3 && readLE32(&systems[queue + 24 + 20]) == 2);
    const std::vector<uint8_t> &orders = *written.file("ordInfo");
    CHECK(orders[32 + 8] == 0xFF && orders[32 + 9] == 0x7F && orders[32 + 20] == 30);
    // A queue emptied leaves its items' build orders and counts 0, their
    // buildings and ships as they were.
    GameState emptied;
    CHECK(!GameState::load(tmp / "game5.sav", emptied));
    emptied.data().galaxy.systems[0].queue.clear();
    CHECK(!emptied.save(tmp / "game7.sav"));
    SaveFiles empty;
    CHECK(!empty.open(tmp / "game7.sav"));
    const std::vector<uint8_t> &q = *empty.file("systInfo");
    const size_t e = q.size() - 108;
    CHECK(readLE32(&q[e]) == 0 && readLE32(&q[e + 20]) == 0 && q[e + 8] == 154 && readLE32(&q[e + 96]) == 0);
    CHECK(readLE32(&q[e + 24]) == 0 && q[e + 24 + 16] == 30);
    // Saved again unchanged: the same file.
    GameState reread;
    CHECK(!GameState::load(tmp / "game5.sav", reread) && !reread.save(tmp / "game5.sav"));
    SavedGame c;
    CHECK(!readSavedGame(tmp / "game5.sav", c) && c.empires[4].credits == 900);

    // What the files have no room for isn't written: a system no longer
    // the player's (its record would lose its production queue).
    GameState lost = state;
    lost.data().galaxy.systems[0].control = 1;
    CHECK(bool(lost.save(tmp / "game6.sav")));
    CHECK(!std::filesystem::exists(tmp / "game6.sav"));
    // Nor a game that wasn't read from a save.
    CHECK(bool(GameState(g).save(tmp / "game6.sav")));
}

void testShipsAddedAndRemoved(const std::filesystem::path &tmp) {
    writeFile(tmp / "game0.sav", makeFullSave());
    GameState state;
    CHECK(!GameState::load(tmp / "game0.sav", state));
    SavedGame &g = state.data();
    // 40 ships, more than the list has room for, in task forces of one;
    // then the first task force taken out, as the game takes one out:
    // the last in its place.
    for (int i = 1; i <= 40; ++i) {
        SavedShip ship = g.ships[0];
        ship.id = g.nextShipId++;
        ship.name = "IRW Ship " + std::to_string(i);
        ship.taskForce = ship.id;
        ship.agility = 13;
        SavedTaskForce force;
        force.id = ship.id;
        force.owner = 4;
        force.ships = 1;
        force.shipIds = {ship.id};
        force.speed = 2;
        force.abilities = 0x0C12;
        g.ships.push_back(ship);
        g.taskForces.push_back(force);
        ++g.nextTaskForceId;
    }
    g.ships.erase(g.ships.begin());
    g.taskForces[0] = g.taskForces.back();
    g.taskForces.pop_back();
    CHECK(!state.save(tmp / "game1.sav"));
    SavedGame b;
    CHECK(!readSavedGame(tmp / "game1.sav", b));
    CHECK(b.ships.size() == 40 && b.ships[0].name == "IRW Ship 1" && b.ships[39].agility == 13);
    CHECK(b.taskForces.size() == 40 && b.taskForces[0].id == 40 && b.taskForces[0].shipIds == std::vector<int>{40});
    CHECK(b.taskForces[0].speed == 2 && b.taskForces[0].abilities == 0x0C12 && b.taskForces[0].firstColonyShip == -1);
    CHECK(b.nextShipId == 41 && b.nextTaskForceId == 41);
    SaveFiles files;
    CHECK(!files.open(tmp / "game1.sav"));
    // The room grown by half each time from 32 to 48; GTForceList in the
    // task forces' order; a new task force's unused ship numbers -1.
    CHECK(readLE32(&(*files.file("GShipHead"))[0x14]) == 48 && files.file("GShipList")->size() == 48 * 116);
    const std::vector<uint8_t> &list = *files.file("GTForceList");
    CHECK(readLE16(&list[0]) == 1 && readLE16(&list[39 * 108]) == 40);
    CHECK(readLE32(&list[0x0C]) == 0xFFFFFFFF);
    // The Romulans' task forces, listed in their numbers' order.
    const std::vector<uint8_t> &romulans = *files.file("alienTFInfo4");
    CHECK(romulans.size() == 4 + 40 * 2 && readLE32(&romulans[0]) == 40);
    CHECK(readLE16(&romulans[4]) == 1 && readLE16(&romulans[4 + 39 * 2]) == 40);

    // A ship a computer player's plans list (an agent's AgtSh#) can't be
    // taken out.
    SaveFiles planned;
    CHECK(!planned.open(tmp / "game0.sav"));
    planned.add("AgtSh4") = {0, 0};
    CHECK(!planned.write(tmp / "planned.sav"));
    GameState plans;
    CHECK(!GameState::load(tmp / "planned.sav", plans));
    plans.data().ships.clear();
    plans.data().taskForces.clear();
    CHECK(bool(plans.save(tmp / "game2.sav")));
}

void testOutpostsAndTreaties(const std::filesystem::path &tmp) {
    writeFile(tmp / "game0.sav", makeFullSave());
    GameState state;
    CHECK(!GameState::load(tmp / "game0.sav", state));
    SavedGame &g = state.data();
    // A Romulan outpost, built, in the last sector, and a non-aggression treaty
    // with the Federation, as the game's are when made.
    SavedOutpost outpost;
    outpost.name = "Outpost";
    outpost.owner = 4;
    outpost.sector = 5;
    outpost.shipClass = 91;
    outpost.buildCost = 1430;
    outpost.constructed = 1430;
    outpost.hitPoints = 105;
    g.galaxy.outposts.push_back(outpost);
    SavedTreaty treaty;
    treaty.name = "Federation";
    treaty.number = g.nextTreatyNumber++;
    treaty.type = 1;
    treaty.from = 4;
    treaty.to = 1;
    treaty.startTurn = 22;
    treaty.endTurn = 47;
    treaty.duration = 25;
    g.treaties.push_back(treaty);
    CHECK(!state.save(tmp / "game1.sav"));
    SavedGame b;
    CHECK(!readSavedGame(tmp / "game1.sav", b));
    CHECK(b.galaxy.outposts.size() == 1 && b.galaxy.outposts[0].shipClass == 91 &&
          b.galaxy.outposts[0].hitPoints == 105);
    CHECK(b.galaxy.outposts[0].buildCost == 1430 && b.galaxy.outposts[0].constructed == 1430);
    CHECK(b.galaxy.sectors[5].starbase == 5 && b.galaxy.sectors[4].starbase == -1);
    CHECK(b.treaties.size() == 1 && b.treaties[0].name == "Federation" && b.treaties[0].duration == 25);
    CHECK(b.nextTreatyNumber == 1 && b.treaties[0].number == 0 && b.treaties[0].endTurn == 47);
    SaveFiles files;
    CHECK(!files.open(tmp / "game1.sav"));
    // galInfo counts it; it gives its row and column too.
    CHECK(readLE16(&(*files.file("galInfo"))[0x10]) == 1);
    const std::vector<uint8_t> &bases = *files.file("starBaseInfo");
    CHECK(bases.size() == 92 && readLE32(&bases[0x30]) == 1 && readLE32(&bases[0x34]) == 2);
    const std::vector<uint8_t> &t = *files.file("treaty");
    CHECK(t.size() == 8 + 116 && readLE16(&t[8 + 0x70]) == 0xFFFF);

    // What isn't known of them stays with them as others come and go.
    (*files.file("starBaseInfo"))[0x58] = 7;
    (*files.file("treaty"))[8 + 0x50] = 9;
    CHECK(!files.write(tmp / "game2.sav"));
    GameState again;
    CHECK(!GameState::load(tmp / "game2.sav", again));
    SavedGame &a = again.data();
    outpost.sector = 0;
    a.galaxy.outposts.insert(a.galaxy.outposts.begin(), outpost);
    treaty.number = a.nextTreatyNumber++;
    a.treaties.insert(a.treaties.begin(), treaty);
    CHECK(!again.save(tmp / "game3.sav"));
    SaveFiles kept;
    CHECK(!kept.open(tmp / "game3.sav"));
    CHECK((*kept.file("starBaseInfo"))[92 + 0x58] == 7 && (*kept.file("starBaseInfo"))[0x58] == 0);
    CHECK((*kept.file("treaty"))[8 + 116 + 0x50] == 9 && readLE32(&(*kept.file("treaty"))[4]) == 2);
    // And taken out, nothing is left of them.
    a.galaxy.outposts.clear();
    a.treaties.clear();
    CHECK(!again.save(tmp / "game3.sav"));
    SavedGame c;
    CHECK(!readSavedGame(tmp / "game3.sav", c) && c.galaxy.outposts.empty() && c.treaties.empty());
    CHECK(c.galaxy.sectors[0].starbase == -1 && c.galaxy.sectors[5].starbase == -1 && c.nextTreatyNumber == 2);

    // The Romulans' agent (number 2) notes the turn a peace treaty they took
    // began, in its entry for the race that offered it.
    SaveFiles agents;
    CHECK(!agents.open(tmp / "game0.sav"));
    Bytes agent(12, 0);
    agent[0] = 2;
    agent[8] = 4;
    agents.add("AIAgent0") = agent;
    Bytes view(2 * 532, 0);
    view[532] = 1;
    agents.add("AgtDp2") = view;
    CHECK(!agents.write(tmp / "agents.sav"));
    GameState peace;
    CHECK(!GameState::load(tmp / "agents.sav", peace));
    treaty.number = peace.data().nextTreatyNumber++;
    treaty.from = 1;
    treaty.to = 4;
    peace.data().treaties = {treaty};
    CHECK(!peace.save(tmp / "agents.sav"));
    SaveFiles noted;
    CHECK(!noted.open(tmp / "agents.sav"));
    CHECK(readLE16(&(*noted.file("AgtDp2"))[532 + 0x200]) == 22 && readLE16(&(*noted.file("AgtDp2"))[0x200]) == 0);
    peace.data().treaties.clear();
    CHECK(!peace.save(tmp / "agents.sav"));
    CHECK(!noted.open(tmp / "agents.sav") && readLE16(&(*noted.file("AgtDp2"))[532 + 0x200]) == 0);

    // Two outposts can't share a sector, nor two treaties a number.
    a.galaxy.outposts = {outpost, outpost};
    CHECK(bool(again.save(tmp / "game4.sav")));
    a.galaxy.outposts.clear();
    a.treaties = {treaty, treaty};
    CHECK(bool(again.save(tmp / "game4.sav")));
}

} // namespace

static const reluva::test::Suite
    kSuite("botf.unit.saving",
           {
               {"lzss compression", [](const std::filesystem::path &) { testCompression(); }},
               {"checks", [](const std::filesystem::path &) { testChecks(); }},
               {"alt.res written", [](const std::filesystem::path &tmp) { testWriteAltRes(tmp); }},
               {"save files", [](const std::filesystem::path &tmp) { testSaveFiles(tmp); }},
               {"saved game written", [](const std::filesystem::path &tmp) { testWriteSavedGame(tmp); }},
               {"ships added and removed", [](const std::filesystem::path &tmp) { testShipsAddedAndRemoved(tmp); }},
               {"outposts and treaties added and removed",
                [](const std::filesystem::path &tmp) { testOutpostsAndTreaties(tmp); }},
           });
