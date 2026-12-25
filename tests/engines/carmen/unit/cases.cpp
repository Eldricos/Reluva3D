// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's cases by their rules alone: how the places are joined,
// the thief's trail, what there's to find out on it, the hours, and the
// evidence.

#include "engines/carmen/game/case.h"

#include "engines/carmen/game/places.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <functional>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::carmen;

namespace {

constexpr int kSeeds = 40;
constexpr std::array<int, 4> kEraStarts = {400, 1300, 1700, 1900};
constexpr std::array<int, 4> kEraEnds = {1299, 1699, 1899, 1959};

struct Fixture {
    GameData data;
    Chance chance;
    Places places;
    Varieties varieties;
    Case theCase{data, places, chance, varieties};

    explicit Fixture(const std::filesystem::path &game, int seed = 1) : chance(uint32_t(seed)) {
        CHECK(!data.open({test::makeCarmen(game, true)}, game));
        CHECK(!places.open(data.file(DataFile::kPlaces), chance));
        CHECK(!theCase.open());
    }
    // A new case, with the agent where it starts.
    void begin(int rank, int solved = 0) {
        CHECK(!theCase.begin(rank, solved));
        theCase.allotHours();
        goTo(theCase.scene());
    }
    void goTo(int place) {
        theCase.arrive(place);
        CHECK(!theCase.findClues());
    }
    int elsewhere() const {
        const std::vector<int> &ways = theCase.ways();
        return *std::ranges::find_if(ways, [&](int way) { return way != theCase.hideout(); });
    }
    // To where the thief can't go on from.
    void corner(int rank) {
        begin(rank);
        while (!theCase.cornered())
            goTo(theCase.hideout());
    }
};

void testVariety() {
    Chance chance(7);
    Variety variety;
    for (int round = 0; round < 20; ++round) {
        std::set<int> picked;
        for (int i = 0; i < 6; ++i)
            picked.insert(variety.pick(chance, 6));
        CHECK(picked.size() == 6 && *picked.rbegin() == 5);
    }
    // One that's put back can come again, and one that isn't wanted never does.
    Variety other;
    for (int i = 0; i < 3; ++i)
        CHECK(other.pick(chance, 4, 2) != 2);
    for (int i = 0; i < 50; ++i) {
        const int which = other.pick(chance, 4, 2);
        CHECK(which != 2);
        other.putBack(which);
    }
    CHECK(Variety().pick(chance, 1, 0) == 0); // but if there's no other
}

void testJoins() {
    std::vector<std::string> names;
    for (int i = 0; i < kPlaces; ++i)
        names.push_back(std::string(1, char('A' + i * 7 % 24)));
    for (int seed = 0; seed < kSeeds; ++seed) {
        Chance chance{uint32_t(seed)};
        const Joins joins = joinPlaces(names, chance);
        // The length of the shortest way round from a place back to it.
        const auto within = [&](const auto &self, int from, int to, int before, int trips) -> bool {
            return std::ranges::any_of(joins[size_t(from)], [&](int next) {
                return next != before && (next == to || (trips > 1 && self(self, next, to, from, trips - 1)));
            });
        };
        for (int i = 0; i < kPlaces; ++i) {
            const std::vector<int> &others = joins[size_t(i)];
            CHECK(others.size() >= 2 && others.size() <= size_t(kMostJoins)); // so that the thief can always go on
            for (const int other : others)
                CHECK(other != i && std::ranges::count(joins[size_t(other)], i) == 1);
            CHECK(std::ranges::is_sorted(others, {}, [&](int other) { return names[size_t(other)]; }));
            CHECK(!within(within, i, i, -1, 5));
        }
        Chance again{uint32_t(seed)};
        CHECK(joinPlaces(names, again) == joins);
    }
}

void testTrail(const std::filesystem::path &tmp) {
    for (int seed = 0; seed < kSeeds; ++seed) {
        const int rank = seed % kRanks;
        Fixture f(tmp / "game", seed);
        const Case &c = f.theCase;
        f.begin(rank);
        CHECK(c.hours() >= 38 + rank && c.hours() <= 42 + rank && c.theftYear() == 1500);
        CHECK(c.names().at(kTreasureName) == "a crown" && c.names().at(kThiefPronoun).ends_with("e"));
        CHECK(c.here() == c.scene() && c.onTrail() && !c.cornered() && !c.henchman());
        std::set<int> henchmen;
        int trips = 0;
        for (int before = c.here(); !c.cornered(); ++trips, before = c.here()) {
            CHECK(std::ranges::count(c.ways(), c.hideout()) == 1);
            const int trip = f.theCase.tripHours();
            CHECK(trip >= 2 && trip <= 4);
            f.goTo(c.hideout());
            CHECK(c.hideout() != before && (c.cornered() || c.onTrail()));
            if (const auto henchman = c.henchman()) {
                CHECK(*henchman >= 0 && *henchman < 7 && c.cry() < 5 && c.early() == (trips < 1));
                henchmen.insert(*henchman);
                f.theCase.dismissHenchman();
                CHECK(!c.henchman());
            }
        }
        CHECK(trips == rank + 3 && int(henchmen.size()) == std::min(trips - 1, 7));
    }
}

void testClues(const std::filesystem::path &tmp) {
    std::set<std::string> told;
    std::set<std::string> seen;
    for (int seed = 0; seed < kSeeds; ++seed) {
        Fixture f(tmp / "game", seed);
        Case &c = f.theCase;
        f.begin(seed % kRanks);
        CHECK(c.searchHours(kInformant) == 1);
        const Clue witness = c.search(kWitness);
        CHECK(witness.words.ends_with(":\r\xff\x01said\xff\x02left.") && c.yearAt(c.hideout()) == 1501);
        c.endSearch(kWitness);
        CHECK(!c.firstSearch() && c.searchHours(kInformant) == 2 && c.searchHours(kScanner) == 1);
        const Clue informant = c.search(kInformant);
        CHECK(informant.words.ends_with("had gone.") || informant.words.ends_with("was going."));
        CHECK(c.yearAt(c.hideout()) == (informant.words.ends_with("was going.") ? 1502 : 1503));
        const Clue scanner = c.search(kScanner);
        CHECK(scanner.pictured == scanner.words.empty() && scanner.more.empty());
        CHECK(c.yearAt(c.hideout()) == (scanner.pictured ? 1504 : 1505));
        CHECK(scanner.pictured ? c.nameObject().ends_with("a map") || c.nameObject().ends_with("a lamp")
                               : scanner.words.ends_with("."));
        // What's told of the thief is true: the install's phrases say which trait it is, and which kind.
        for (const Clue &clue : {witness, informant})
            if (!clue.more.empty()) {
                const auto trait = std::ranges::count(clue.more, 'A');
                CHECK(c.suspect(c.thief()).traits.at(size_t(trait)) == std::ranges::count(clue.more, 'B'));
                told.insert(clue.more);
            }

        // At a wrong place nobody knows of anything, and the trail stays as it was.
        const int hideout = c.hideout();
        const int scene = c.here();
        const int wrong = f.elsewhere();
        const int year = c.yearAt(wrong);
        const int era = c.place(wrong).era;
        CHECK(year >= kEraStarts[size_t(era)] && year <= kEraEnds[size_t(era)]);
        f.goTo(wrong);
        CHECK(!c.onTrail() && !c.cornered() && c.firstSearch() && c.hideout() == hideout);
        for (const Source source : {kWitness, kInformant, kScanner}) {
            CHECK(!c.finds(source));
            const Clue &clue = c.search(source);
            CHECK((clue.words == "AAA" || clue.words == "BBB") && clue.more.empty() && !clue.pictured);
        }
        f.goTo(scene);
        CHECK(c.onTrail() && !c.search(kWitness).words.empty() && c.search(kWitness).words != "AAA");
    }
    CHECK(told.size() > 8);
}

void testCorner(const std::filesystem::path &tmp) {
    for (int seed = 0; seed < kSeeds; ++seed) {
        Fixture f(tmp / "game", seed);
        Case &c = f.theCase;
        f.corner(seed % kRanks);
        // Whoever is asked first only warns, with someone of the thief's there the first time.
        const auto first = Source(seed % kSources);
        CHECK(!c.finds(first));
        const Clue warning = c.search(first);
        CHECK(warning.words == "A BAAB A" || warning.words == "A ABBA A" || warning.words == "B BAAB B" ||
              warning.words == "B ABBA B");
        CHECK(warning.accomplice >= 0 && warning.accomplice < 6 && warning.voice >= 0 && warning.voice < 4);
        c.endSearch(first);
        CHECK(!c.finds(first) && c.search(first).accomplice < 0 && c.search(first).words == warning.words);
        const auto one = Source((first + 1) % kSources);
        const auto other = Source((first + 2) % kSources);
        CHECK(c.finds(one) != c.finds(other));
        const Clue &second = c.search(c.finds(one) ? other : one);
        CHECK(second.accomplice >= 0 && second.accomplice != warning.accomplice && second.words != warning.words);
        // The thief stays there.
        const int here = c.here();
        f.goTo(f.theCase.ways().front());
        CHECK(!c.cornered() && c.hideout() == here);
    }
}

void testEvidence(const std::filesystem::path &tmp) {
    Fixture f(tmp / "game");
    Case &c = f.theCase;
    f.begin(0);
    CHECK(!c.anyEvidence() && c.matches().size() == size_t(kSuspects) && c.evidenceWords(0).empty());
    c.changeEvidence(0);
    CHECK(c.anyEvidence() && c.evidenceWords(0) == "A" && c.matches().size() == 8);
    c.changeEvidence(0);
    CHECK(c.evidenceWords(0) == "B" && c.matches().size() == 8);
    c.changeEvidence(0);
    CHECK(c.evidence(0) == 0 && c.evidenceWords(0).empty());
    for (int trait = 0; trait < kTraits; ++trait)
        while (c.evidence(trait) != c.suspect(c.thief()).traits[size_t(trait)])
            c.changeEvidence(trait);
    CHECK(c.matches() == std::vector<int>{c.thief()});
    for (int i = 0; i < 2; ++i) // of a kind that no other of theirs goes with
        c.changeEvidence(3);
    CHECK(c.matches().empty() && !c.warrant());

    c.setWarrant(3);
    c.spend(5);
    const int left = c.hours();
    c.spend(left - 1);
    CHECK(c.hours() == 1 && c.warrant() == 3);
    c.spend(2);
    CHECK(c.hours() == 0);
    // All of that is gone with the next case.
    f.begin(0);
    CHECK(!c.anyEvidence() && !c.warrant() && c.hours() > 30);
}

void testThieves(const std::filesystem::path &tmp) {
    Fixture f(tmp / "game");
    const auto next = [&](int rank, int solved) {
        CHECK(!f.theCase.begin(rank, solved));
        return f.theCase.thief();
    };
    // The leader only comes for someone of the highest rank but one, and as their fiftieth case at the latest. The
    // others come round.
    std::set<int> thieves;
    for (int i = 0; i < kSuspects - 1; ++i)
        thieves.insert(next(1, 0));
    CHECK(thieves.size() == size_t(kSuspects - 1) && !thieves.contains(0));
    CHECK(next(5, 49) == 0 && next(5, 60) == 0);
    Fixture g(tmp / "game", 3);
    thieves.clear();
    for (int i = 0; i < kSuspects; ++i) {
        CHECK(!g.theCase.begin(5, 48));
        thieves.insert(g.theCase.thief());
    }
    CHECK(thieves.size() == size_t(kSuspects));
    // One who got away can be next again.
    Fixture h(tmp / "game", 4);
    std::vector<int> all;
    for (int i = 0; i < 60; ++i) {
        CHECK(!h.theCase.begin(0, 0));
        all.push_back(h.theCase.thief());
        h.theCase.letGo();
    }
    CHECK(std::ranges::adjacent_find(all) != all.end());
}

} // namespace

static const test::Suite kSuite("carmen.unit.cases", {{"variety", [](const std::filesystem::path &) { testVariety(); }},
                                                      {"joins", [](const std::filesystem::path &) { testJoins(); }},
                                                      {"trail", testTrail},
                                                      {"clues", testClues},
                                                      {"corner", testCorner},
                                                      {"evidence", testEvidence},
                                                      {"thieves", testThieves}});
