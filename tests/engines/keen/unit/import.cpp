// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Commander Keen's unit tests: importing each game from its CD's folders.

#include "common/detection.h"
#include "engines/registry.h"

#include "tests/engines/keen/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

std::vector<std::string> names(const ImportPlan &plan) {
    std::vector<std::string> out;
    for (const ImportPlan::File &file : plan.files)
        out.push_back(file.to);
    return out;
}

// The CD, or either of its folders: a plan a game, of that game's own files, each playable from where it goes.
void testCd(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("keen");
    keen::test::makeCd(tmp / "cd");
    CHECK(engine->planImport(tmp / "cd" / "k1inst").size() == 3);
    CHECK(engine->planImport(tmp / "cd" / "k4inst").size() == 2);
    const std::vector<ImportPlan> plans = engine->planImport(tmp / "cd");
    CHECK(plans.size() == keen::games().size());
    CHECK(importGames(plans).size() == plans.size());
    CHECK(importLanguageChoices(plans).empty());
    for (size_t i = 0; i < std::min(plans.size(), keen::games().size()); ++i) {
        const keen::Game &game = keen::games()[i];
        CHECK(plans[i].game.gameId == game.id && plans[i].incomplete.empty());
        std::vector<std::string> expected;
        for (const keen::ReleaseFile &file : game.files)
            expected.emplace_back(file.name);
        std::ranges::stable_sort(expected);
        CHECK(names(plans[i]) == expected);
        CHECK(!runImport(plans[i], tmp / game.id, [](uint64_t, uint64_t) { return true; }));
        const std::vector<DetectedGame> found = engine->detect(tmp / game.id);
        CHECK(found.size() == 1 && found[0].gameId == game.id);
        CHECK(!engine->verifyGameFiles(game.id, tmp / game.id));
    }
}

// What the game wrote beside its files comes too, the CD's version numbers don't, and another game's stay.
void testWhatIsTaken(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("keen");
    keen::test::makeInstall(keen::games()[3], tmp / "a");
    std::filesystem::rename(tmp / "a" / "GAMEMAPS.CK4", tmp / "a" / "gamemaps.ck4;1");
    for (const char *name : {"SAVEGAM0.CK4", "CONFIG.CK4", "SAVEGAM0.CK5", "gghint.exe", "CK4", "readme.ck4x"})
        test::writeFile(tmp / "a" / name, {1});
    test::writeFile(tmp / "a" / "folder.ck4" / "inside.ck4", {1});
    keen::test::makeInstall(keen::games()[3], tmp / "b"); // a second copy: the first is taken
    const std::vector<ImportPlan> plans = engine->planImport(tmp);
    CHECK(plans.size() == 1);
    CHECK(!plans.empty() &&
          names(plans[0]) == std::vector<std::string>({"AUDIO.CK4", "CONFIG.CK4", "EGAGRAPH.CK4", "KEEN4E.EXE",
                                                       "SAVEGAM0.CK4", "gamemaps.ck4"}));
    CHECK(!plans.empty() && plans[0].files.front().from.parent_path().filename() == "a");
    CHECK(engine->planImport(tmp / "a" / "folder.ck4").empty());
    CHECK(engine->planImport(tmp / "missing").empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("keen.unit.import", {
                                   {"the CD", [](const std::filesystem::path &tmp) { testCd(tmp); }},
                                   {"what is taken", [](const std::filesystem::path &tmp) { testWhatIsTaken(tmp); }},
                               });
