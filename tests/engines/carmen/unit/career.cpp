// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's agents at every rank: what a solved case brings them,
// the test for a new rank, the end of a career, and a case put off till
// another time.

#include "engines/carmen/game/career.h"

#include "tests/engines/carmen/at_work.h"

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::carmen;

namespace {

using enum AtWork::Small;

constexpr uint16_t kAlarm = 10900;

std::string right(const std::string &word) {
    return word;
}
std::string wrong(const std::string &) {
    return "C";
}

// As the files have it, which is what the next time goes by.
std::optional<Agent> kept(const std::filesystem::path &tmp) {
    Agency agency(tmp / "saves");
    CHECK(!agency.open());
    return agency.agents().empty() ? std::nullopt : std::optional(agency.agents()[0]);
}

void testCounted(const std::filesystem::path &tmp) {
    // A word for each case, and a commendation for every tenth at the highest rank.
    for (const auto &[rank, cases] : std::vector<std::pair<int, int>>{{1, 1}, {4, 33}, {6, 58}, {6, 59}}) {
        AtWork f(tmp, rank, cases);
        f.solve().goOn(1).noMore();
        CHECK(f.work() == Next::kHome);
        const auto agent = kept(tmp);
        CHECK(agent && agent->rank == rank && agent->cases == cases + 1);
    }
}

void testPromotions(const std::filesystem::path &tmp) {
    // How many cases there have been at each rank but the last ones, and what the Chief says of the next: that it's
    // theirs, and with every other a new desk and who's there.
    constexpr std::array<std::pair<int, int>, 5> kRankEnds = {{{0, 3}, {5, 1}, {14, 3}, {24, 1}, {34, 3}}};
    for (size_t rank = 0; rank < kRankEnds.size(); ++rank) {
        const auto [cases, words] = kRankEnds[rank];
        AtWork f(tmp, int(rank), cases, 5 + int(rank));
        f.solve().answer({right}).goOn(words).noMore();
        CHECK(f.work() == Next::kHome && !f.heard.contains(kAlarm));
        const auto agent = kept(tmp);
        CHECK(agent && agent->rank == rank + 1 && agent->cases == cases + 1);
        CHECK(f.dashboard->names().at(kAgentRank) == f.data.rankName(int(rank) + 1));
    }
}

void testAnswers(const std::filesystem::path &tmp) {
    // Four wrong ones, then the word with other capitals and spaces around it.
    const auto careless = [](const std::string &word) {
        std::string typed;
        for (const char letter : word)
            typed += char(letter - 'A' + 'a');
        return word.size() > 10 ? typed : " " + typed + " "; // as many as fit
    };
    const auto nothing = [](const std::string &) { return std::string(); };
    AtWork patient(tmp);
    patient.solve().answer({wrong, wrong, nothing, wrong, careless}).goOn(3).noMore();
    CHECK(patient.work() == Next::kHome && !patient.heard.contains(kAlarm) && kept(tmp)->rank == 1);
    // The fifth ends the game, and the case hasn't been solved.
    AtWork f(tmp, 1, 5);
    f.solve().answer({wrong, wrong, wrong, wrong, wrong});
    CHECK(!f.work() && f.steps.empty() && f.heard.contains(kAlarm));
    const auto agent = kept(tmp);
    CHECK(agent && agent->rank == 1 && agent->cases == 5);
}

void testShown(const std::filesystem::path &tmp) {
    // The answer is under the line it's typed on, unless the player wants to look it up.
    for (const bool shown : {true, false}) {
        AtWork f(tmp);
        f.showAnswer = shown;
        bool seen = false;
        const auto look = [&] {
            CHECK(f.shown(210, 114) == 15);
            for (int y = 127; y < 139; ++y)
                for (int x = 190; x < 306; ++x)
                    seen = seen || f.shown(x, y) == 14;
        };
        // What's typed starts four pixels in.
        const auto lookAtTyped = [&] {
            const auto dark = [&](int x) {
                int count = 0;
                for (int y = 112; y < 126; ++y)
                    count += f.shown(x, y) == 0;
                return count;
            };
            int letters = 0;
            for (int x = 210; x < 290; ++x)
                letters += dark(x);
            CHECK(!dark(206) && !dark(209) && letters);
        };
        // Asked for as the question comes, and typed three seconds later.
        const auto lookFirst = [&](const std::string &word) {
            f.player.at(f.now + 2500, look);
            f.player.at(f.now + 4000, lookAtTyped);
            return word;
        };
        f.solve().answer({lookFirst}).goOn(3).noMore();
        CHECK(f.work() == Next::kHome && seen == shown);
    }
}

void testLeader(const std::filesystem::path &tmp) {
    AtWork f(tmp, 5, 49);
    f.solve().goOn(4).noMore();
    CHECK(f.work() == Next::kHome);
    const auto agent = kept(tmp);
    CHECK(agent && agent->rank == 6 && agent->cases == 50);
    Agency later(tmp / "saves");
    CHECK(!later.open() && later.fame() == std::vector<std::string>({"Ada"}));
}

void testRetired(const std::filesystem::path &tmp) {
    AtWork f(tmp, 6, 79);
    f.solve().goOn(2); // and home, with no question about another case
    CHECK(f.work() == Next::kHome && !f.agency.current() && f.agency.agents().empty() && !kept(tmp));
}

void testSaved(const std::filesystem::path &tmp) {
    AtWork f(tmp, 2, 7);
    const auto toThief = [&] { return f.theCase->hideout(); };
    f.begin().travel(toThief).travel(toThief).enter([&] { return f.theCase->thief(); });
    std::optional<SavedCase> before;
    f.then([&] { before = f.theCase->save(); }).large(kAbort).small(kFirst);
    CHECK(f.work() == Next::kHome && before->moved == 3 && before->warrant == f.theCase->thief() + 1);
    CHECK(kept(tmp)->saved == 1 && f.agency.current()->saved == 1);

    // Another run of the game, where the places are joined in another way till it's back.
    Chance chance(77);
    CHECK(!f.places.open(f.data.file(DataFile::kPlaces), chance) && f.places.joins() != before->joins);
    f.varieties = {};
    CHECK(!f.theCase->begin(0, 0));
    f.small(kYes).goOn(4).then([&] {
        // The trip back is for no hours, and the thief doesn't go on for it.
        SavedCase now = f.theCase->save();
        now.told = before->told; // there are new clues, which can tell more
        CHECK(now == *before && f.theCase->henchman() && f.theCase->theftYear() == 1500);
        CHECK(kept(tmp)->saved == 0 && f.dashboard->names().at(kTreasureName) == "a crown");
    });
    // It can be saved again, and then be let go of for a new one.
    f.large(kAbort).small(kFirst);
    CHECK(f.work() == Next::kHome && kept(tmp)->saved == 1);
    f.small(kBack).solve().goOn(1).noMore();
    CHECK(f.work() == Next::kHome && kept(tmp)->saved == 0 && kept(tmp)->cases == 8);
}

void testLost(const std::filesystem::path &tmp) {
    // Neither one that isn't there, nor one with a treasure there isn't can be gone on with: there's a new one.
    AtWork f(tmp, 1, 2);
    f.begin().large(kAbort).small(kFirst);
    CHECK(f.work() == Next::kHome);
    const std::filesystem::path file = tmp / "saves" / kCasesFile;
    std::vector<uint8_t> bytes;
    CHECK(readFile(file, bytes));
    bytes[5] = 9;
    writeFile(file, bytes);
    const Agent agent = *f.agency.current();
    for (const bool there : {true, false}) {
        if (!there)
            std::filesystem::remove(file);
        CHECK(!f.agency.update(agent));
        f.small(kYes).goOn(1).solve().goOn(1).noMore();
        CHECK(f.work() == Next::kHome && kept(tmp)->saved == 0 && kept(tmp)->cases == 3);
    }
}

} // namespace

static const test::Suite kSuite("carmen.unit.career", {{"counted", testCounted},
                                                       {"promotions", testPromotions},
                                                       {"answers", testAnswers},
                                                       {"shown", testShown},
                                                       {"leader", testLeader},
                                                       {"retired", testRetired},
                                                       {"saved", testSaved},
                                                       {"lost", testLost}});
