// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What achievements are judged by, in matches made up in the program's
// memory, the set earned by them, and the files fair play checks.
//
//   reluva-tests yahtzee.unit.progress

#include "engines/yahtzee/progress.h"

#include "common/achievements.h"
#include "engines/achievement_sets.h"
#include "engines/registry.h"
#include "engines/yahtzee/play_files.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::yahtzee;

namespace {

enum Mode : uint32_t { kTriple, kPainted, kClassic, kBattle, kPyramid };
enum Kind : uint32_t { kPerson = 1, kMrYahtzee, kMrDumb, kMsLower, kMsSmart };

constexpr uint32_t kUpperBonus = 0x07;
constexpr uint32_t kColorBonus = 0x0e;
constexpr uint32_t kThreeOfAKind = 0x10;
constexpr uint32_t kFullHouse = 0x12;
constexpr uint32_t kYahtzee = 0x15;
constexpr uint32_t kChance = 0x16;
constexpr uint32_t kRainbow = 0x17;
constexpr uint32_t kFlush = 0x1a;

const std::vector<uint32_t> &rowsOf(Mode mode) {
    static const std::vector<uint32_t> kStandard = {1, 2, 3, 4, 5, 6, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16};
    static const std::vector<uint32_t> kPyramidRows = {1, 2, 3, 4, 0x10, 0x11, 0x12, 0x15, 0x16, 0x1c, 0x1d};
    static const std::vector<uint32_t> kPaintedRows = {1,   2,    3,    4,    5,    6,    9,    0xa,  0xb,  0xc,
                                                       0xd, 0x11, 0x12, 0x14, 0x15, 0x17, 0x18, 0x19, 0x1a, 0x1b};
    return mode == kPyramid ? kPyramidRows : mode == kPainted ? kPaintedRows : kStandard;
}

// A match laid out as the program has it, the game's own set judged on it.
class Match {
public:
    Match() {
        achievements::AchievementSet set;
        if (Error err = builtInAchievements("yahtzee", "yahtzee", set))
            test::fail(err.message);
        _session = std::make_unique<achievements::Session>(
            "yahtzee/yahtzee", std::move(set), achievements::Play::kFair, _store,
            [this](const achievements::Event &event) {
                if (event.achievement)
                    earned.insert(event.achievement->id);
            },
            [] { return 1; });
    }

    void start(Mode mode, std::initializer_list<Kind> kinds) {
        _mode = mode;
        cpu.write32(kGame + 0x94, 0);
        cpu.write32(kGame + 0xc4, mode);
        cpu.write32(kGame + 0x204, kNodes);
        uint32_t node = kNodes;
        uint32_t at = player(0);
        for (const Kind kind : kinds) {
            const bool last = node == kNodes + 0x10 * (uint32_t(kinds.size()) - 1);
            cpu.write32(node, last ? 0 : node + 0x10);
            cpu.write32(node + 8, at);
            cpu.write32(at + 0xc, kind);
            cpu.write32(at + 0x10, kind == kPerson ? 0 : 0x1234);
            for (uint32_t cell = 0; cell < 90; ++cell) {
                cpu.write32(at + 0x14 + cell * 4, uint32_t(-1));
                cpu.write32(at + 0x17c + cell * 4, 0);
            }
            node += 0x10;
            at += kPlayerSize;
        }
        progress.begun(kGame);
        judge();
    }

    static uint32_t player(uint32_t index) { return kPlayers + index * kPlayerSize; }
    void set(uint32_t who, uint32_t row, int points, uint32_t column = 1) {
        cpu.write32(player(who) + 0x14 + (row * 3 + column) * 4, uint32_t(points));
    }

    // As a person scores, after `rolls` of the dice.
    void score(uint32_t row, int points, uint32_t rolls = 3, uint32_t column = 1, bool byBonus = false) {
        set(0, row, points, column);
        cpu.write32(player(0) + 0x17c + (row * 3 + column) * 4, byBonus);
        cpu.write32(kGame + 0x94, player(0));
        cpu.write32(kGame + 0x9c, row);
        cpu.write32(kGame + 0xa0, column);
        cpu.write32(kGame + 0xb4, rolls == 1 ? 2 : 3);
        cpu.write32(kGame + 0xb8, rolls == 3 ? 6 : 0);
        progress.scored();
        judge();
    }
    void undo() {
        set(0, cpu.read32(kGame + 0x9c), -1, cpu.read32(kGame + 0xa0));
        cpu.write32(kGame + 0x94, 0);
        progress.undone();
        judge();
    }

    // Every cell still empty filled with `points`, the person's last.
    void finish(int points, uint32_t players = 1, int others = 0) {
        for (uint32_t who = players; who-- > 0;)
            for (const uint32_t row : rowsOf(_mode))
                for (uint32_t column = 1; column <= (_mode == kTriple ? 3u : 1u); ++column)
                    if (cpu.read32(player(who) + 0x14 + (row * 3 + column) * 4) == uint32_t(-1))
                        set(who, row, who ? others : points, column);
        cpu.write32(kGame + 0x94, 0);
        progress.scored();
        judge();
    }

    void judge() {
        _session->tick([&](const std::string &name) { return progress.fact(name); });
    }
    int64_t fact(const char *name) const { return progress.fact(name).value_or(-1); }

    x86::Cpu cpu{16u << 20};
    Progress progress{cpu};
    std::set<std::string> earned;

private:
    static constexpr uint32_t kGame = 0x500000;
    static constexpr uint32_t kNodes = 0x501000;
    static constexpr uint32_t kPlayers = 0x502000;
    static constexpr uint32_t kPlayerSize = 0x400;

    Mode _mode = kClassic;
    achievements::UnlockStore _store;
    std::unique_ptr<achievements::Session> _session;
};

void testFacts() {
    Match match;
    for (const std::string &name : Progress::facts())
        CHECK(!match.progress.fact(name));
    match.start(kClassic, {kPerson, kMsSmart, kMrDumb});
    for (const std::string &name : Progress::facts())
        CHECK(match.progress.fact(name));
    CHECK(!match.progress.fact("match.weather"));
    CHECK(match.fact("match.mode") == kClassic && match.fact("match.opponents") == 2);
    CHECK(match.fact("match.ms-smart") == 1 && match.fact("match.mr-dumb") == 1 && match.fact("match.ms-lower") == 0);
    CHECK(match.fact("match.total") == 0 && match.fact("match.zeros") == 0 && match.fact("match.over") == 0);

    // A Yahtzee, then one that's worth a bonus, used as a full house.
    match.score(kYahtzee, 50);
    CHECK(match.fact("match.yahtzees") == 1 && match.fact("match.yahtzee-bonuses") == 0);
    match.set(0, kYahtzee, 150);
    match.score(kFullHouse, 25, 1, 1, true);
    CHECK(match.fact("match.yahtzees") == 2 && match.fact("match.yahtzee-bonuses") == 1);
    CHECK(match.fact("match.first-rolls") == 0 && match.fact("match.total") == 175);
    match.score(kChance, 0);
    CHECK(match.fact("match.zeros") == 1);

    // Level with the best of the others is no win, and a match goes on until the last card is full.
    match.finish(0, 1);
    CHECK(match.fact("match.over") == 0 && match.fact("match.won") == 0);
    match.finish(0, 3, 0);
    CHECK(match.fact("match.over") == 1 && match.fact("match.won") == 1);
    match.set(1, kChance, 175);
    CHECK(match.fact("match.won") == 0);
    match.set(1, kChance, 174);
    CHECK(match.fact("match.won") == 1);

    // Triple's cards have three columns, and three bonuses.
    match.start(kTriple, {kPerson});
    for (uint32_t column = 1; column <= 3; ++column)
        match.set(0, kUpperBonus, int(35 * column), column);
    CHECK(match.fact("match.upper-bonuses") == 3 && match.fact("match.total") == 210);
    match.finish(1);
    CHECK(match.fact("match.over") == 1 && match.fact("match.won") == 0 && match.fact("match.total") == 249);
}

void testWhatCounts() {
    Match match;
    match.start(kClassic, {kPerson});
    // From a first roll, unless it's taken back.
    match.score(kThreeOfAKind, 20, 1);
    CHECK(match.fact("match.first-rolls") == 0);
    match.score(kFullHouse, 0, 1);
    CHECK(match.fact("match.first-rolls") == 0);
    match.score(kFullHouse, 25, 3);
    CHECK(match.fact("match.first-rolls") == 0);
    match.score(kFullHouse, 25, 1);
    CHECK(match.fact("match.first-rolls") == 1);
    match.undo();
    CHECK(match.fact("match.first-rolls") == 0 && match.fact("match.total") == 20);

    // A saved match has none, however it's gone on with; the next new one has them.
    match.progress.loaded();
    CHECK(!match.progress.fact("match.total"));
    match.score(kFullHouse, 25);
    CHECK(!match.progress.fact("match.total"));
    match.start(kClassic, {kPerson});
    CHECK(match.fact("match.total") == 0);

    // Two people, or none.
    match.start(kBattle, {kPerson, kPerson});
    CHECK(!match.progress.fact("match.mode"));
    match.start(kBattle, {kMrDumb, kMsSmart});
    CHECK(!match.progress.fact("match.mode"));
}

void testEarned() {
    const auto earnedBy = [](auto play) {
        Match match;
        play(match);
        return match.earned;
    };
    using Ids = std::set<std::string>;
    CHECK((earnedBy([](Match &match) {
               match.start(kClassic, {kPerson});
               match.finish(1);
           }) == Ids{"for-the-record", "five-of-a-kind", "nothing-wasted"}));
    // Not already over when it was first seen.
    CHECK((earnedBy([](Match &match) {
               match.start(kClassic, {kPerson});
               match.progress.loaded();
               match.finish(1);
           }).empty()));
    CHECK((earnedBy([](Match &match) {
               match.start(kPyramid, {kPerson});
               match.score(kYahtzee, 50);
               match.score(kFullHouse, 25, 3, 1, true);
           }) == Ids{"five-of-a-kind"}));
    CHECK((earnedBy([](Match &match) {
               match.start(kBattle, {kPerson, kMsSmart});
               match.finish(0, 2, 1);
           }) == Ids{"for-the-record"}));

    // The whole set.
    Match all;
    all.start(kClassic, {kPerson, kMsSmart, kMsSmart, kMsSmart});
    all.set(0, kUpperBonus, 35);
    all.score(kYahtzee, 50, 1);
    all.set(0, kYahtzee, 150);
    all.score(kFullHouse, 25, 3, 1, true);
    all.finish(20, 4);
    all.start(kTriple, {kPerson, kMrYahtzee});
    all.set(0, kUpperBonus, 35, 1);
    all.set(0, kUpperBonus, 70, 2);
    all.judge();
    all.finish(60, 2);
    all.start(kPainted, {kPerson, kMsLower});
    all.score(kRainbow, 35);
    all.score(kFlush, 45);
    all.set(0, kColorBonus, 25);
    all.score(kYahtzee, 0);
    all.finish(20, 2);
    all.start(kPyramid, {kPerson, kMrDumb});
    all.score(0x1c, 15);
    all.score(0x1d, 20);
    all.finish(30, 2);
    all.start(kBattle, {kPerson, kMrDumb});
    all.finish(1, 2);
    achievements::AchievementSet set;
    CHECK(!builtInAchievements("yahtzee", "yahtzee", set));
    for (const achievements::Achievement &achievement : set.achievements)
        if (!all.earned.contains(achievement.id))
            test::fail(achievement.id + " wasn't earned");
}

void put(const std::filesystem::path &file, const std::string &text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

void testPlayFiles(const std::filesystem::path &tmp) {
    put(tmp / "YAHTZEE.EXE", "the program");
    put(tmp / "DYAHTZEE.EXE", "another edition's");
    put(tmp / "DLLS/WIN95/MFC40.DLL", "a library");
    put(tmp / "SCRIPTS/DIE.RWX", "a die");
    const std::vector<PlayFiles> before = playFiles(tmp, "YAHTZEE.EXE");
    CHECK(before.size() == 2 && before[0].count == 2 && before[1].count == 1);
    const auto altered = [&] {
        std::string which;
        const std::vector<PlayFiles> now = playFiles(tmp, "YAHTZEE.EXE");
        for (size_t i = 0; i < now.size(); ++i)
            if (now[i].digest != before[i].digest)
                which += now[i].what + ";";
        return which;
    };
    // What FUNSTUFF.TXT invites changing, another edition's program, and a shape no program names.
    put(tmp / "WAVES/DICE.WAV", "a sound");
    put(tmp / "TEXTURES/DIE.BMP", "a picture");
    put(tmp / "DYAHTZEE.EXE", "changed");
    put(tmp / "SCRIPTS/PAINTED2.RWX", "unused");
    CHECK(altered().empty());
    put(tmp / "SCRIPTS/DIE.RWX", "a loaded die");
    CHECK(altered() == "dice and cups;");
    put(tmp / "DLLS/WIN95/MFC40.DLL", "a changed library");
    CHECK(altered() == "programs;dice and cups;");
}

void testFairPlay(const std::filesystem::path &tmp) {
    GameTarget target;
    target.engineId = target.gameId = "yahtzee";
    target.path = tmp;
    // Only an edition's own program is known, which can't be made up here: the game-files test has the real ones.
    put(tmp / "YAHTZEE" / "YAHTZEE.EXE", "made up");
    CHECK(findEngine("yahtzee")->fairPlayProblems(target).size() == 1);
}

} // namespace

static const test::Suite kSuite("yahtzee.unit.progress",
                                {
                                    {"facts", [](const std::filesystem::path &) { testFacts(); }},
                                    {"what counts", [](const std::filesystem::path &) { testWhatCounts(); }},
                                    {"achievements earned", [](const std::filesystem::path &) { testEarned(); }},
                                    {"play files", testPlayFiles},
                                    {"fair play", testFairPlay},
                                });
