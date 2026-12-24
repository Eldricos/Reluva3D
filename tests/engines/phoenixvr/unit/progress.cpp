// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the game says of its progress, its achievements earned by it, the
// scripts' own skips in a fair session, and the files fair play checks.
//
//   reluva-tests phoenixvr.unit.progress

#include "engines/phoenixvr/game/progress.h"

#include "common/achievements.h"
#include "engines/achievement_sets.h"
#include "engines/phoenixvr/game/game.h"
#include "engines/phoenixvr/play_files.h"
#include "engines/registry.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

using Ids = std::vector<std::string>;

void write(const std::filesystem::path &file, const std::string &data) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << data;
}

const char *const kStart = "[test]:-1\r\n"
                           "\tLoad_Context()\r\n";

// Levels with some of the game's variables, under their own names.
void makeGame(const std::filesystem::path &game) {
    write(game / "game.exe", "MZ");
    write(game / "Script.lst", "[warp]:menu.vr, menu.tst\r\n");
    write(game / "level1" / "Script.lst", std::string("[var]:SAFE_STATUS=0\r\n"
                                                      "[var]:LOCK_EC=1\r\n"
                                                      "[warp]:hall.vr, hall.tst\r\n") +
                                              kStart +
                                              "\tSet_Jump_Key(_KEY_A, room.vr)\r\n"
                                              "[warp]:room.vr\r\n"
                                              "[warp]:LoadBack.vr\r\n");
    write(game / "level1" / "hall.tst", "spots");
    write(game / "Level2" / "Script.lst", std::string("[var]:SAFE_STATUS=0\r\n"
                                                      "[var]:LOCK_AJ=1\r\n"
                                                      "[var]:TEXT_NEWS2=0\r\n"
                                                      "[var]:BATH_SAND\r\n"
                                                      "[var]:SALON_SAND\r\n"
                                                      "[warp]:library.vr\r\n") +
                                              kStart + "[warp]:LoadBack.vr\r\n");
    write(game / "level5" / "Script.lst", "[var]:BOMB\r\n"
                                          "[var]:GRIDDLERS\r\n"
                                          "[var]:LOCK_BOX=1\r\n"
                                          "[var]:LOCK_BOX4=1\r\n"
                                          "[var]:M1\r\n"
                                          "[var]:M4\r\n"
                                          "[var]:M5\r\n"
                                          "[var]:M6\r\n"
                                          "[var]:M7\r\n"
                                          "[var]:M8\r\n"
                                          "[warp]:warpg1.vr\r\n"
                                          "[warp]:warpG3.vr\r\n");
}

// The game's own set, judged as it's played: the ids earned, in order.
class Player {
public:
    explicit Player(const std::filesystem::path &folder) : _folder(folder) {
        achievements::AchievementSet set;
        if (Error err = builtInAchievements("phoenixvr", "shmummy", set))
            test::fail(err.message);
        session = std::make_unique<achievements::Session>(
            "phoenixvr/shmummy", std::move(set), achievements::Play::kFair, _store,
            [this](const achievements::Event &event) {
                if (event.achievement)
                    earned.push_back(event.achievement->id);
            },
            [] { return 1; });
        game.setAchievements(session.get());
        game.setSaveFolder(folder / "saves");
    }

    void start(const std::string &level) {
        CHECK(!game.start(_folder, level));
        game.step(false);
    }
    void set(const std::string &variable, float value) {
        game.interpreter().setVariable(variable, value);
        game.step(false);
    }

    std::unique_ptr<achievements::Session> session;
    Ids earned;
    Game game;

private:
    std::filesystem::path _folder;
    achievements::UnlockStore _store;
};

void testFacts(const std::filesystem::path &tmp) {
    makeGame(tmp / "game");
    Player player(tmp / "game");
    Game &g = player.game;
    auto fact = [&](const std::string &name) { return progressFact(g, name); };
    player.start("");
    for (const std::string &name : progressFacts())
        CHECK(!fact(name));
    // The two safes are different ones.
    player.start("level1");
    player.set("SAFE_STATUS", 3);
    CHECK(fact("story.level") == 1 && fact("museum.safe") == 3 && !fact("upstairs.safe") && !fact("no.such-fact"));
    player.start("level2");
    CHECK(fact("story.level") == 2 && !fact("museum.safe") && fact("upstairs.safe") == 0);
    // Sand looked at twice is 1, not 2.
    player.set("BATH_SAND", 2);
    player.set("BATH_SAND", 1);
    CHECK(fact("upstairs.sand") == 1);

    player.start("level5");
    CHECK(fact("tomb.chests") == 4); // of six, two are locked here
    player.set("LOCK_BOX", 0);
    CHECK(fact("tomb.chests") == 5);
    player.set("GRIDDLERS", 1);
    CHECK(fact("tomb.grid") == 0);
    player.set("GRIDDLERS", 1.5f);
    CHECK(fact("tomb.grid") == 1);
    player.set("M1", 1);
    CHECK(fact("tomb.machine") == 1);
}

void testEarning(const std::filesystem::path &tmp) {
    makeGame(tmp / "game");
    Player player(tmp / "game");
    player.start("level1");
    CHECK(player.earned.empty());
    player.set("SAFE_STATUS", 3);
    CHECK(player.earned == Ids{"hard-to-crack"});
    CHECK(!player.game.save(0));
    player.game.endLevel();
    player.start("level2");
    CHECK((player.earned == Ids{"hard-to-crack", "where-theres-smoke"}));
    player.set("LOCK_AJ", 0);
    CHECK(!player.game.save(1));

    // What a saved game holds earns nothing: loaded in its own level, from another and from the menu.
    Player another(tmp / "game");
    another.start("level1");
    CHECK(!another.game.load(0));
    another.game.step(false);
    CHECK(progressFact(another.game, "museum.safe") == 3 && another.earned.empty());
    for (const char *from : {"level1", ""}) {
        another.start(from);
        CHECK(!another.game.load(1));
        another.game.step(false);
        CHECK(another.game.loadPending());
        another.start("level2");
        CHECK(progressFact(another.game, "upstairs.library") == 1 && another.earned.empty());
    }
    // What's done after does.
    another.set("SAFE_STATUS", 3);
    CHECK(another.earned == Ids{"private-papers"});
}

void testEnding(const std::filesystem::path &tmp) {
    makeGame(tmp / "game");
    auto machine = [&](float seconds) {
        auto player = std::make_unique<Player>(tmp / "game");
        player->start("level5");
        player->set("BOMB", seconds);
        player->set("M1", 2);
        for (const char *part : {"M4", "M5", "M6", "M7"})
            player->set(part, 1);
        return player;
    };
    CHECK(machine(3601)->earned.empty());
    const auto player = machine(3600);
    CHECK(player->earned == Ids{"time-to-spare"});
    // The end is the last warp with the machine set off, not either alone.
    CHECK(player->game.goTo("warpG3.vr"));
    player->game.step(false);
    CHECK(player->game.goTo("warpg1.vr"));
    player->set("M8", 1);
    CHECK(player->earned.size() == 1);
    CHECK(player->game.goTo("warpG3.vr"));
    player->game.step(false);
    CHECK((player->earned == Ids{"time-to-spare", "case-closed"}));
}

void testSkips(const std::filesystem::path &tmp) {
    makeGame(tmp / "game");
    Player player(tmp / "game");
    player.start("level1");
    auto press = [&] {
        player.game.setKey('A', true);
        player.game.step(false);
        player.game.setKey('A', false);
        player.game.step(false);
        return player.game.warp()->picture;
    };
    CHECK(press() == "hall.vr" && player.session->play() == achievements::Play::kFair);
    player.session->becomeCasual("A test.");
    CHECK(press() == "room.vr");
}

std::string sentence(const std::string &what) {
    return "The files of its " + what + " aren't a known release's.";
}

void testPlayFiles(const std::filesystem::path &tmp) {
    makeGame(tmp / "known");
    const auto known = playFiles(tmp / "known");
    CHECK(known.size() == 3 && known[0].count == 4 && known[1].count == 1 && known[2].count == 1);
    const std::vector<PlayRelease> releases = {{"known", {known[0].digest, known[1].digest, known[2].digest}}};

    int copies = 0;
    auto altered = [&](auto change) {
        const auto copy = tmp / std::to_string(++copies);
        makeGame(copy);
        change(copy);
        return alteredPlayFiles(playFiles(copy), releases);
    };
    // Names' case, pictures and saved games decide nothing.
    CHECK(altered([](const auto &copy) {
              std::filesystem::rename(copy / "Level2", copy / "moved");
              std::filesystem::rename(copy / "moved", copy / "LEVEL2");
              write(copy / "level1" / "hall.vr", "a picture");
              write(copy / "data" / "Slot0.sav", "a save");
          }).empty());
    CHECK(altered([](const auto &copy) { write(copy / "level1" / "Script.lst", "[warp]:room.vr\r\n"); }) ==
          Ids{sentence("scripts")});
    CHECK(altered([](const auto &copy) { write(copy / "level1" / "hall.tst", "wider"); }) ==
          Ids{sentence("hot spots")});
    CHECK(altered([](const auto &copy) { write(copy / "level5" / "more.tst", ""); }) == Ids{sentence("hot spots")});
    CHECK(altered([](const auto &copy) { write(copy / "game.exe", "MZ, another grid"); }) == Ids{sentence("game.exe")});

    // The engine's own reasons: the stand-in is no release's.
    GameTarget target;
    target.engineId = "phoenixvr";
    target.gameId = "shmummy";
    target.path = tmp / "known";
    const MetaEngine &engine = *findEngine("phoenixvr");
    CHECK((engine.fairPlayProblems(target) == Ids{sentence("scripts"), sentence("hot spots"), sentence("game.exe")}));
    CHECK(engine.gameplayCapabilities("shmummy").achievementFacts == progressFacts());
}

const test::Suite kSuite("phoenixvr.unit.progress", {{"facts", testFacts},
                                                     {"earning", testEarning},
                                                     {"ending", testEnding},
                                                     {"skips", testSkips},
                                                     {"play files", testPlayFiles}});

} // namespace
