// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's agents: the files they're kept in, and what the agency
// does with them.

#include "engines/carmen/formats/agents.h"

#include "common/stream.h"
#include "engines/carmen/game/agency.h"
#include "tests/support/test.h"

#include <span>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::carmen;

namespace {

void testNames() {
    CHECK(sameName("Ann Lee", "aNN lEE") && !sameName("Ann", "Ann ") && !sameName("Ann", "Amn"));
    CHECK(sameName("", "") && !sameName("[", "{")); // only letters have capitals
    CHECK(nameBefore("ada", "Bo") && nameBefore("Bo", "bob") && !nameBefore("BO", "bo") && !nameBefore("Cy", "bo"));
}

void testRoster() {
    const std::vector<Agent> agents = {{"Ada", 0, 0, 0}, {"Nineteen characters", 6, 79, 3}};
    CHECK(agents[1].name.size() == size_t(kLongestName));
    const std::vector<uint8_t> bytes = writeRoster(agents);
    CHECK(bytes.size() == 554 && bytes[0] == 2 && bytes[1] == 0 && bytes[2] == 'A');
    CHECK(bytes[2 + 23 + 20] == 6 && bytes[2 + 23 + 21] == 79 && bytes[2 + 23 + 22] == 3);
    std::vector<Agent> read;
    CHECK(!readRoster(bytes, read) && read.size() == 2);
    CHECK(read[0].name == "Ada" && read[1].name == agents[1].name && read[1].rank == 6 && read[1].cases == 79 &&
          read[1].saved == 3);

    // What's after the last is left over from others.
    std::vector<uint8_t> other = bytes;
    other[2 + 2 * 23] = 'X';
    CHECK(!readRoster(other, read) && read.size() == 2);

    for (const size_t size : {size_t(0), size_t(1), bytes.size() - 1})
        CHECK(readRoster(std::span(bytes).first(size), read));
    const auto damaged = [&](size_t at, uint8_t byte) {
        std::vector<uint8_t> bad = bytes;
        bad[at] = byte;
        return bool(readRoster(bad, read));
    };
    CHECK(damaged(0, 25) && damaged(1, 1));  // more than there's room for
    CHECK(damaged(0, 3));                    // one without a name
    CHECK(damaged(2 + 23 + 19, 'x'));        // one that doesn't end
    CHECK(damaged(2 + 20, uint8_t(kRanks))); // no such rank
    CHECK(read.size() == 2);                 // still the last that could be read
}

void testFame() {
    std::vector<std::string> read;
    const std::vector<uint8_t> bytes = writeFame({"Wendy", "Tim"});
    CHECK(bytes.size() == 482 && !readFame(bytes, read) && read == std::vector<std::string>({"Wendy", "Tim"}));
    CHECK(readFame(std::span(bytes).first(481), read) && readFame(writeRoster({}), read));
}

void testFloors() {
    const auto floorOf = [](int rank) { return Agent{"A", uint8_t(rank), 0, 0}.floor(); };
    CHECK(floorOf(0) == 2 && floorOf(1) == 3 && floorOf(2) == 3 && floorOf(3) == 4 && floorOf(4) == 4);
    CHECK(floorOf(5) == 5 && floorOf(6) == 5);
}

void testAgency(const std::filesystem::path &tmp) {
    // A folder that isn't there yet.
    const std::filesystem::path folder = tmp / "saves" / "carmen";
    Agency agency(folder);
    CHECK(!agency.open() && agency.agents().empty() && agency.fame().empty() && !std::filesystem::exists(folder));
    CHECK(!agency.hire({"cy", 0, 0, 0}) && !agency.hire({"Bo", 1, 5, 0}) && !agency.hire({"ada", 0, 0, 0}));
    CHECK(agency.agents()[0].name == "ada" && agency.agents()[2].name == "cy");
    CHECK(agency.find("BO") == &agency.agents()[1] && !agency.find("Di"));

    writeFile(folder / kFameFile, writeFame({"Wendy"}));
    Agency later(folder);
    CHECK(!later.open() && later.agents().size() == 3 && later.agents()[1].cases == 5);
    CHECK(later.fame() == std::vector<std::string>({"Wendy"}));
    CHECK(!later.dismiss(1) && later.agents().size() == 2 && !later.find("Bo"));
    std::vector<uint8_t> bytes;
    CHECK(readFile(folder / kRosterFile, bytes) && bytes == writeRoster(later.agents()));

    // Changed, honoured, and gone.
    later.signIn(*later.find("cy"));
    CHECK(!later.update({"cy", 5, 49, 0}) && later.find("cy")->cases == 49 && later.current()->rank == 5);
    CHECK(!later.honor() && later.fame() == std::vector<std::string>({"Wendy", "cy"}));
    CHECK(!later.retire() && !later.current() && !later.find("cy"));
    // The first of the Hall of Fame makes room.
    later.signIn(*later.find("ada"));
    for (int i = 2; i <= kMostAgents; ++i)
        CHECK(!later.honor());
    CHECK(later.fame().size() == size_t(kMostAgents) && later.fame()[0] == "cy" && later.fame()[23] == "ada");
    CHECK(readFile(folder / kFameFile, bytes) && bytes == writeFame(later.fame()));

    for (int i = 0; !later.full(); ++i)
        CHECK(!later.hire({"X" + std::to_string(i), 0, 0, 0}));
    CHECK(later.agents().size() == size_t(kMostAgents));
}

void testTrouble(const std::filesystem::path &tmp) {
    // A damaged one is told of, and stays.
    writeFile(tmp / kRosterFile, {1, 2, 3});
    Agency damaged(tmp);
    const Error err = damaged.open();
    CHECK(err && err.message.find(kRosterFile) != std::string::npos);
    std::vector<uint8_t> bytes;
    CHECK(readFile(tmp / kRosterFile, bytes) && bytes.size() == 3);

    // Where a folder can't be made, they're there till the game ends.
    writeFile(tmp / "file", {0});
    Agency nowhere(tmp / "file" / "saves");
    CHECK(!nowhere.open());
    CHECK(nowhere.hire({"Ada", 0, 0, 0}) && nowhere.find("ada"));
    // With no folder at all, nobody has asked for them to be kept.
    Agency none({});
    CHECK(!none.open() && !none.hire({"Ada", 0, 0, 0}) && !none.dismiss(0) && none.agents().empty());
}

} // namespace

static const test::Suite kSuite("carmen.unit.agents", {{"names", [](const std::filesystem::path &) { testNames(); }},
                                                       {"roster", [](const std::filesystem::path &) { testRoster(); }},
                                                       {"fame", [](const std::filesystem::path &) { testFame(); }},
                                                       {"floors", [](const std::filesystem::path &) { testFloors(); }},
                                                       {"agency", testAgency},
                                                       {"trouble", testTrouble}});
