// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/fair_saves.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {
using namespace reluva;
namespace fs = std::filesystem;

void write(const fs::path &file, const std::string &text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary | std::ios::trunc) << text;
}

std::string read(const fs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// The folders of what was saved after fair play ended.
std::vector<fs::path> aside(const fs::path &game) {
    std::vector<fs::path> found;
    for (const auto &entry : fs::directory_iterator(game))
        if (entry.path().filename().string().starts_with("from-fair-play-"))
            found.push_back(entry.path());
    return found;
}

// Nothing in fair play's folder but the saves.
bool tidy(const fs::path &game) {
    return std::distance(fs::directory_iterator(game / kFairPlayFolder), {}) == 1;
}

void testFairSession(const fs::path &tmp) {
    write(tmp / "slot", "casual");
    FairSaves saves(tmp);
    fs::path moved;
    CHECK(!saves.recover() && !fs::exists(tmp / kFairPlayFolder));
    CHECK(!saves.open() && fs::is_empty(saves.saves())); // the casual save isn't taken over
    write(saves.saves() / "deep" / "slot", "fair");
    CHECK(!saves.close(moved) && moved.empty());
    CHECK(tidy(tmp) && aside(tmp).empty());
    // The next one goes on from it, one that crashed among them.
    FairSaves next(tmp);
    CHECK(!next.recover() && !next.open());
    write(next.saves() / "deep" / "slot", "fairer");
    FairSaves after(tmp);
    CHECK(!after.recover() && read(after.saves() / "deep" / "slot") == "fairer");
    CHECK(tidy(tmp) && read(tmp / "slot") == "casual");
}

void testDrop(const fs::path &tmp) {
    FairSaves saves(tmp);
    fs::path moved;
    CHECK(!saves.recover() && !saves.open());
    write(saves.saves() / "deep" / "slot", "fair");
    CHECK(!saves.drop());
    write(saves.saves() / "deep" / "slot", "cheated");
    write(saves.saves() / "new", "cheated");
    CHECK(!saves.drop()); // again changes nothing
    CHECK(!saves.close(moved));
    CHECK(tidy(tmp) && read(saves.saves() / "deep" / "slot") == "fair" && !fs::exists(saves.saves() / "new"));
    CHECK((aside(tmp) == std::vector<fs::path>{moved}));
    CHECK(read(moved / "deep" / "slot") == "cheated" && read(moved / "new") == "cheated");
}

// Each state a session or the tidying after it can be cut short in.
void testCutShort(const fs::path &tmp) {
    struct Case {
        const char *name;
        bool saves; // the folder in use, with "cheated" in it once there's a copy or a mark
        bool before;
        bool dropped;
        bool partial;
        const char *fair; // what the fair save is after recovery; null: none
        bool moved;
    };
    for (const Case &c : {Case{"in fair play", true, false, false, false, "used", false},
                          Case{"while copying", true, false, false, true, "used", false},
                          Case{"after the copy", true, true, false, false, "copy", true},
                          Case{"copied, and marked", true, true, true, false, "copy", true},
                          Case{"between the moves", false, true, false, false, "copy", false},
                          Case{"no copy could be made", true, false, true, true, nullptr, true},
                          Case{"no copy, and moved", false, false, true, false, nullptr, false}}) {
        const fs::path game = tmp / c.name;
        const fs::path root = game / kFairPlayFolder;
        write(root / "open", "");
        if (c.saves)
            write(root / "saves" / "slot", "used");
        if (c.before)
            write(root / "before" / "slot", "copy");
        if (c.dropped)
            write(root / "dropped", "");
        if (c.partial)
            write(root / "partial" / "slot", "us");
        for (int time = 0; time < 2; ++time) { // twice: the second has nothing to do
            FairSaves saves(game);
            bool ok = !saves.recover();
            ok = ok && fs::exists(saves.saves() / "slot") == (c.fair != nullptr);
            ok = ok && (!c.fair || read(saves.saves() / "slot") == c.fair);
            ok = ok && aside(game).size() == (c.moved ? 1u : 0u);
            ok = ok && (!c.moved || read(aside(game)[0] / "slot") == "used");
            ok = ok && !fs::exists(root / "dropped") && !fs::exists(root / "before") && !fs::exists(root / "partial");
            if (!ok)
                test::fail(std::string("cut short ") + c.name);
        }
        FairSaves next(game);
        CHECK(!next.open() && fs::is_directory(next.saves()));
    }
}

// A copy that fails, as on a full disk: nothing of it counts as fair any more.
void testNoCopy(const fs::path &tmp) {
    FairSaves saves(tmp);
    CHECK(!saves.recover() && !saves.open());
    write(saves.saves() / "slot", "fair");
    write(tmp / kFairPlayFolder / "before" / "in the way", ""); // the copy can't take its name
    CHECK(saves.drop());
    fs::remove_all(tmp / kFairPlayFolder / "before");
    write(saves.saves() / "slot", "cheated");
    fs::path moved;
    CHECK(!saves.close(moved) && !moved.empty());
    CHECK(read(moved / "slot") == "cheated" && !fs::exists(saves.saves()));
}

void testInTheWay(const fs::path &tmp) {
    write(tmp / "a" / kFairPlayFolder, "a file");
    CHECK(FairSaves(tmp / "a").recover());
    CHECK(FairSaves(tmp / "a").open());
    write(tmp / "b" / kFairPlayFolder / "saves", "a file");
    CHECK(FairSaves(tmp / "b").open());
    CHECK(read(tmp / "b" / kFairPlayFolder / "saves") == "a file");
}

const test::Suite kSuite("common.unit.fair_saves", {{"a fair session", testFairSession},
                                                    {"fair play ended", testDrop},
                                                    {"cut short", testCutShort},
                                                    {"no copy", testNoCopy},
                                                    {"something in the way", testInTheWay}});
} // namespace
