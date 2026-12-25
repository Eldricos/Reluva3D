// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What Elite Force's achievements are judged by, on a player's record made
// up here, the set earned by it, and what fair play puts back or refuses.
//
//   reluva-tests idtech3.unit.achievements

#include "common/achievements.h"
#include "engines/achievement_sets.h"
#include "engines/idtech3/cvars.h"
#include "engines/idtech3/eliteforce/play_files.h"
#include "engines/idtech3/eliteforce/sp_progress.h"
#include "engines/registry.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>

using namespace reluva;
using namespace reluva::idtech3;
using namespace reluva::idtech3::eliteforce;

namespace {

using Ids = std::set<std::string>;

// A level under way, the game's own set judged on it.
class Game {
public:
    Game() {
        achievements::AchievementSet set;
        if (Error err = builtInAchievements("idtech3", "stvef", set))
            test::fail(err.message);
        for (const achievements::Achievement &achievement : set.achievements)
            all.insert(achievement.id);
        _session = std::make_unique<achievements::Session>(
            "idtech3/stvef", std::move(set), achievements::Play::kFair, _store,
            [this](const achievements::Event &event) {
                if (event.achievement)
                    earned.insert(event.achievement->id);
            },
            [] { return 1; });
        source.player = [this](int32_t offset) { return _record.count(offset) ? _record[offset] : 0; };
        source.cvars = &cvars;
        source.expansion = true;
        cvars.set("g_spskill", "0");
        go("borg1");
    }

    void go(const std::string &map) {
        source.map = map;
        judge();
    }
    void story(int objective, int standing) { set(0x2ac + 8 * objective + 4, standing); }
    void tour(int objective, int standing) { set(0xaa4 + 8 * objective + 4, standing); }
    /** The record is a saved game's, or a new game's. */
    void interrupt() { _session->interrupt(); }
    void judge() {
        _session->tick([this](const std::string &name) { return SpProgress::fact(source, name); });
    }
    std::optional<int64_t> fact(const char *name) const { return SpProgress::fact(source, name); }

    CvarStore cvars;
    SpProgress::Source source;
    Ids earned;
    Ids all;

private:
    void set(int offset, int value) {
        _record[offset] = value;
        judge();
    }

    std::map<int32_t, int32_t> _record;
    achievements::UnlockStore _store;
    std::unique_ptr<achievements::Session> _session;
};

void testFacts() {
    Game game;
    CHECK(game.fact("level") == 1);
    CHECK(game.fact("skill") == 0);
    CHECK(game.fact("foster") == 0);
    CHECK(game.fact("brig") == 0);
    CHECK(!game.fact("range") && !game.fact("tour-codes") && !game.fact("tour-secrets"));
    CHECK(!game.fact("no such fact"));
    game.story(2, 2);
    CHECK(game.fact("odell") == 2);

    // Off the story's own levels.
    game.go("tutorial");
    CHECK(!game.fact("level") && game.fact("hirogen") == 0);
    game.go("_brig");
    CHECK(!game.fact("level") && game.fact("brig") == 1);
    game.go("_holodeck_camelot");
    CHECK(game.fact("range") == 0);
    game.story(16, 1);
    CHECK(game.fact("range") == 20);

    // The tour has the story's levels among its own, and objectives of its own.
    game.cvars.set("cg_virtualvoyager", "1");
    game.go("voy15");
    CHECK(!game.fact("level") && !game.fact("foster") && game.fact("tour-codes") == 0);
    game.tour(11, 1);
    game.tour(19, 1);
    game.tour(20, 1); // all of them, not another
    CHECK(game.fact("tour-figures") == 2);
    game.tour(21, 1);
    game.tour(24, 5); // as the tour done leaves it
    game.tour(33, 1);
    game.tour(30, 1); // never set by the game
    CHECK(game.fact("tour-secrets") == 3);

    // 1.x has none.
    game.source.expansion = false;
    CHECK(game.fact("level") == 29 && !game.fact("tour-figures") && game.fact("foster") == 0);
}

void testStory() {
    Game game;
    game.go("borg2");
    game.go("holodeck");
    CHECK((game.earned == Ids{"simulation"}));
    game.go("voy1");
    game.go("voy5");
    game.go("stasis1");
    CHECK((game.earned == Ids{"simulation", "boarders"}));
    game.cvars.set("g_spskill", "1");
    game.go("voy6");
    game.go("scavboss");
    game.story(2, 2);
    game.go("voy9");
    CHECK((game.earned == Ids{"simulation", "boarders", "stasis", "scavengers", "scavengers-hard"}));
    game.story(1, 1);
    game.go("voy13");
    game.go("voy16");
    game.cvars.set("g_spskill", "2");
    game.go("voy20");
    CHECK((game.earned == Ids{"simulation", "boarders", "stasis", "scavengers", "scavengers-hard", "foster", "cube",
                              "dreadnought", "dreadnought-hard", "csatlos", "forge", "forge-hard"}));
}

void testLoading() {
    // One further on than the level left earns nothing; playing on from it does.
    Game game;
    game.interrupt();
    game.go("scavboss");
    game.judge();
    CHECK(game.earned.empty());
    game.go("voy9");
    CHECK((game.earned == Ids{"scavengers", "odell"}));
}

void testWholeSet() {
    Game game;
    game.cvars.set("g_spskill", "2");
    for (const int objective : {0, 1, 6, 58, 71})
        game.story(objective, 1);
    for (const char *map : {"_holodeck_highnoon", "_holodeck_camelot", "_holodeck_temple"}) {
        game.story(16, 0);
        game.go(map);
        game.story(16, 1);
    }
    game.go("_brig");
    game.go("borg1");
    for (const char *map : {"holodeck", "stasis1", "voy6", "voy9", "voy13", "voy16", "voy20"})
        game.go(map);
    game.source.credits = true;
    game.judge();
    game.cvars.set("cg_virtualvoyager", "1");
    game.go("tour/deck02");
    for (int objective = 0; objective < 39; ++objective)
        game.tour(objective, 1);
    for (const std::string &id : game.all)
        if (!game.earned.count(id))
            test::fail("not earned: " + id);
    CHECK(!game.all.empty() && game.earned == game.all);
}

void testRules() {
    CvarStore cvars;
    cvars.set("g_speed", "900");
    cvars.set("g_gravity", "100");
    cvars.set("cg_fov", "100");
    cvars.create("sv_cheats", "1", CvarStore::kServerInfo | CvarStore::kReadOnly);
    keepRulesFair(cvars, true);
    CHECK(cvars.string("sv_cheats") == "0" && cvars.string("g_speed") == "250");
    CHECK(cvars.string("g_gravity") == "100"); // the saved game's own
    keepRulesFair(cvars, false);
    CHECK(cvars.string("g_gravity") == "800");
    CHECK(cvars.string("cg_fov") == "100"); // the player's to choose
}

void write(const std::filesystem::path &path, const std::string &text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

void testFairPlay(const std::filesystem::path &tmp) {
    const MetaEngine &engine = *findEngine("idtech3");
    GameTarget target;
    target.gameId = "stvef";
    target.path = tmp / "game";
    target.savePath = tmp / "save";
    write(target.path / "BaseEF/pak0.pk3", "not the game's");
    write(target.path / "BaseEF/PAK3.PK3", "nor this");
    write(target.path / "efgamex86.dll", "a program");
    write(target.path / "efuix86.dll", "its menus");

    // Of no release: its code and its paks.
    CHECK(engine.fairPlayProblems(target).size() == 2);
    target.settings["mod"] = "mymod";
    CHECK(engine.fairPlayProblems(target).size() == 3);
    target.settings.clear();

    const auto files = [&target](bool expansion = true) { return playFiles(target.path, target.savePath, expansion); };
    const auto before = files();
    CHECK(before.size() == 2 && before[0].count == 2 && before[1].count == 2);
    CHECK(files(false)[1].count == 1); // without the Expansion Pack's

    // Settings, saves and pictures don't matter.
    write(target.path / "BaseEF/efconfig.cfg", "bind x");
    write(target.path / "BaseEF/saves/quik.sav", "a save");
    write(target.savePath / "saves/quik.sav", "a save");
    std::filesystem::create_directories(target.path / "BaseEF/scripts"); // empty
    CHECK(files()[0].digest == before[0].digest && files()[1].digest == before[1].digest);
    CHECK(looseData(target.path, target.savePath).empty());

    // A pak downloaded in Holomatch, or a loose file, is read before the game's own.
    write(target.savePath / "baseEF/pak0.pk3", "downloaded");
    CHECK(files()[1].count == 3 && files()[1].digest != before[1].digest);
    write(target.path / "BaseEF/ext_data/weapons.dat", "stronger");
    write(target.savePath / "baseEF/Real_Scripts/borg1/objective.ibi", "easier");
    CHECK((looseData(target.path, target.savePath) ==
           std::vector<std::string>{"baseEF/Real_Scripts", "baseEF/ext_data"}));
    CHECK(engine.fairPlayProblems(target).size() == 4);
}

const test::Suite kSuite("idtech3.unit.achievements",
                         {
                             {"facts", [](const std::filesystem::path &) { testFacts(); }},
                             {"the story", [](const std::filesystem::path &) { testStory(); }},
                             {"a saved game loaded", [](const std::filesystem::path &) { testLoading(); }},
                             {"the whole set", [](const std::filesystem::path &) { testWholeSet(); }},
                             {"the game's rules", [](const std::filesystem::path &) { testRules(); }},
                             {"fair play", testFairPlay},
                         });

} // namespace
