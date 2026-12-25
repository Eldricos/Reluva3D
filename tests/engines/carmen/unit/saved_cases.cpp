// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's saved cases: one as its file has it, ones that couldn't
// be played, and the file with all the agents'.

#include "engines/carmen/formats/saved_case.h"

#include "common/stream.h"
#include "engines/carmen/game/agency.h"
#include "tests/support/test.h"

#include <span>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::carmen;

namespace {

// Every place joined to the next and the one before, and the first two to two more.
SavedCase makeCase(int hours) {
    SavedCase saved{.hours = hours,
                    .thief = 15,
                    .moves = 9,
                    .moved = 4,
                    .warrant = 3,
                    .treasure = 2,
                    .year = 1492,
                    .evidence = {1, 2, 3, 4, 0},
                    .told = 0x105,
                    .here = 0,
                    .scene = 47,
                    .hideout = 20,
                    .last = 0,
                    .joins = {}};
    for (int i = 0; i < kPlaces; ++i)
        saved.joins.push_back({(i + 1) % kPlaces, (i + kPlaces - 1) % kPlaces});
    saved.joins[0].insert(saved.joins[0].end(), {10, 11});
    saved.joins[1].insert(saved.joins[1].end(), {12, 13});
    return saved;
}

void testBytes() {
    const SavedCase saved = makeCase(33);
    const std::vector<uint8_t> bytes = writeSavedCase(saved);
    const std::vector<uint8_t> start = {33, 16, 9,    4,    3,  3,  0xd4, 0x05, 0, 1,  2,  3,
                                        4,  0,  0x05, 0x01, 10, 57, 30,   10,   4, 11, 57, 20};
    CHECK(bytes.size() == kSavedCaseSize && std::equal(start.begin(), start.end(), bytes.begin()));
    SavedCase read;
    CHECK(!readSavedCase(bytes, read) && read == saved);

    CHECK(readSavedCase(std::span(bytes).first(kSavedCaseSize - 1), read) && readSavedCase({}, read));
    const auto damaged = [&](size_t at, uint8_t byte) {
        std::vector<uint8_t> bad = bytes;
        bad[at] = byte;
        return bool(readSavedCase(bad, read)) && read == saved;
    };
    CHECK(damaged(0, 100));                  // more hours than the clock shows
    CHECK(damaged(1, 0) && damaged(1, 17));  // a thief there isn't
    CHECK(damaged(3, 10) && damaged(4, 17)); // more moves than there are, and a warrant for nobody
    CHECK(damaged(5, 0));                    // no treasure
    for (size_t place = 16; place < 20; ++place)
        CHECK(damaged(place, 9) && damaged(place, 58) && damaged(place, 0));
    CHECK(damaged(20, 1) && damaged(20, 5));   // too few joins, too many
    CHECK(damaged(21, 10) && damaged(21, 57)); // to the place itself, and to one twice
    CHECK(damaged(21, 58));
    // Whatever a file has in it, it's read or refused.
    for (int byte = 0; byte < 256; ++byte)
        (void)readSavedCase(std::vector<uint8_t>(kSavedCaseSize, uint8_t(byte)), read);
}

void testFile(const std::filesystem::path &tmp) {
    const std::filesystem::path file = tmp / kCasesFile;
    Agency agency(tmp);
    for (const char *name : {"Ada", "Bo", "Cy"})
        CHECK(!agency.hire({name, 0, 0, 0}));
    const auto save = [&](const char *name, int hours) {
        agency.signIn(*agency.find(name));
        CHECK(!agency.saveCase(makeCase(hours)));
        return int(agency.current()->saved);
    };
    const auto load = [&](const char *name) {
        agency.signIn(*agency.find(name));
        SavedCase saved;
        return agency.loadCase(saved) ? -1 : saved.hours;
    };
    CHECK(save("Bo", 20) == 1 && save("Ada", 10) == 2 && std::filesystem::file_size(file) == 6241);
    Agency later(tmp);
    CHECK(!later.open() && later.find("bo")->saved == 1 && later.find("Cy")->saved == 0);
    CHECK(load("Bo") == 20 && load("Ada") == 10);

    // The first place that's free, whoever had it.
    agency.signIn(*agency.find("Bo"));
    CHECK(!agency.dropCase() && agency.find("Bo")->saved == 0);
    CHECK(save("Cy", 30) == 1 && load("Ada") == 10 && load("Cy") == 30);

    // Cut short, it still has those before the cut.
    std::filesystem::resize_file(file, 300);
    CHECK(load("Cy") == 30 && load("Ada") == -1);
    CHECK(save("Bo", 40) == 3 && load("Bo") == 40 && load("Cy") == 30 && load("Ada") == -1);
    std::filesystem::remove(file);
    CHECK(load("Cy") == -1);

    // Where it can't be kept, there's none to go on with.
    std::filesystem::create_directories(tmp / (std::string(kRosterFile) + ".new"));
    agency.signIn(*agency.find("Bo"));
    CHECK(!agency.current()->saved || agency.dropCase());
    CHECK(agency.saveCase(makeCase(5)) && !agency.current()->saved && !agency.find("Bo")->saved);
    Agency none({});
    CHECK(!none.hire({"Ada", 0, 0, 0}));
    none.signIn(none.agents()[0]);
    CHECK(none.saveCase(makeCase(5)) && !none.current()->saved);
}

} // namespace

static const test::Suite kSuite("carmen.unit.saved_cases",
                                {{"bytes", [](const std::filesystem::path &) { testBytes(); }}, {"file", testFile}});
