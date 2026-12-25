// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: Star Wars Battlefront's profiles, loading
// screen and rules.

#include "engines/zero/swbf/loading.h"
#include "engines/zero/swbf/profile.h"
#include "engines/zero/swbf/shell_state.h"

#include "tests/support/test.h"

#include <cmath>
#include <set>

using namespace reluva;
using namespace reluva::zero;
using namespace reluva::zero::swbf;

namespace {

void testProfile(const std::filesystem::path &) {
    Profile profile;
    profile.name = u"Zo\u00eb";
    profile.difficulty = 3;
    profile.progress[2] = 4;
    profile.unlocked = 5;
    profile.music = 1;
    profile.mouseSpeed[1] = 7.5f;
    profile.keys[0][0][1] = 0x142;
    profile.video.width = 1600;
    profile.video.bumpMapping = false;
    Profile read;
    CHECK(!read.read(profile.write()));
    CHECK(read.name == profile.name);
    CHECK(read.difficulty == 3);
    CHECK(read.progress == profile.progress);
    CHECK(read.unlocked == 5);
    CHECK(read.music == 1);
    CHECK(read.mouseSpeed == profile.mouseSpeed);
    CHECK(read.keys == profile.keys);
    CHECK(read.video == profile.video);
}

void testPassword(const std::filesystem::path &) {
    Profile profile;
    profile.account = {"zoe", "zoe@example.com", "secret"};
    CHECK(profile.write().find("secret") == std::string::npos);
}

void testReset(const std::filesystem::path &) {
    Profile profile;
    profile.name = u"Zo";
    profile.music = 0;
    profile.keys[1][3] = {1, 2};
    profile.resetSound();
    profile.resetControls(1);
    CHECK(profile.music == Profile().music);
    CHECK(profile.keys == Profile::defaultKeys());
    CHECK(profile.name == u"Zo");
}

void testFiles(const std::filesystem::path &tmp) {
    const SavedFiles files(tmp / "saves", ".profile");
    CHECK(files.list().empty());
    // Whatever a name holds, it stays in the folder.
    const std::u16string odd = u"../a/b:\u00e9";
    CHECK(files.save(odd, "one"));
    CHECK(files.save(u"Bob", "two"));
    CHECK(files.list().size() == 2);
    CHECK(files.has(odd));
    CHECK(files.load(odd) == std::optional<std::string>("one"));
    CHECK(std::distance(std::filesystem::directory_iterator(tmp / "saves"), {}) == 2);
    CHECK(files.remove(odd));
    CHECK(!files.has(odd));
    CHECK(!files.load(odd));
}

void testZoom(const std::filesystem::path &) {
    using Sound = LoadingZoom::Sound;
    const InterfaceRect place{0.25f, 0.5f, 0.5f, 0.75f};
    LoadingZoom zoom({place, place, place}, 2, 1);
    std::set<Sound> heard;
    float seconds = 0;
    const auto until = [&](float to) {
        for (; seconds < to; seconds += 0.05f)
            heard.insert(zoom.step(0.05f));
    };
    // Down to the next picture, then across to it.
    until(0.95f);
    CHECK(std::abs(zoom.frame().top - place.top) < 0.001f);
    CHECK(zoom.frame().left == 0);
    until(1.9f);
    CHECK(std::abs(zoom.frame().left - place.left) < 0.001f);
    CHECK((heard == std::set<Sound>{Sound::kNone, Sound::kDown, Sound::kAcross}));
    // Then it grows to fill the screen.
    until(2.5f);
    CHECK(zoom.grown() > 0.4f && zoom.grown() < 0.6f);
    CHECK(!zoom.isEnding());
    until(3.2f);
    CHECK(zoom.level() == 1);
    CHECK(heard.count(Sound::kZoom) == 1 && heard.count(Sound::kArrive) == 1);
    until(5.8f);
    CHECK(zoom.isEnding() && !zoom.isOver());
    until(6.5f);
    CHECK(zoom.level() == 2 && zoom.isOver());
    CHECK(LoadingZoom().isOver());
}

void testLoadingSettings(const std::filesystem::path &) {
    // The texts' places count from its start.
    static const std::string kTexts = std::string("nab1\0sky\0planet\0NAB1\0", 21);
    const auto item = [](const char *name, std::vector<uint32_t> values, std::vector<ConfigItem> items = {}) {
        ConfigItem out;
        out.name = hashName(name);
        out.values = std::move(values);
        out.texts = {0, reinterpret_cast<const uint8_t *>(kTexts.data()), kTexts.size()};
        out.items = std::move(items);
        return out;
    };
    const auto f = [](float value) { return std::bit_cast<uint32_t>(value); };
    ConfigItem settings;
    settings.items = {
        item("LoadDisplay", {}, {item("SunColor", {f(255), f(0), f(0)})}),
        item("World", {0}, {item("PlanetInfo", {9, 9}), item("PlanetLevel", {f(0), 5, f(10), f(20), f(30), f(40)})})};
    const LoadingSettings read = readLoading(settings, "NAB1");
    CHECK(read.sun[0] == 1 && read.sun[1] == 0);
    CHECK(read.planet == "planet");
    CHECK(read.levels.size() == 1);
    CHECK(!read.levels.empty() && read.levels[0].texture == "sky" && read.levels[0].next.right == 40 &&
          read.levels[0].next.bottom == 60);
    CHECK(readLoading(settings, "end1").levels.empty());
}

} // namespace

// What the rules of a battle come to, set by the menus' scripts.
void testRules(const std::filesystem::path &tmp) {
    ShellState state(tmp, tmp);
    ScriptHost host;
    addMissionFunctions(host, state);
    CHECK(state.canSwitchSides && !state.conquestRules && !state.historicalRules);
    host.runText("ScriptCB_SetHistoricalRulesOn(1) ScriptCB_SetCanSwitchSides(nil)");
    CHECK(state.historicalRules && !state.canSwitchSides);

    host.runText("ScriptCB_MetagameSetBonus(1, 'Hero') ScriptCB_MetagameSetBonus(2, 'Sabotage')");
    CHECK(state.bonuses == (std::array<uint8_t, 2>{0x08, 0x20}));
    host.runText("ScriptCB_MetagameSetBonus(1, 'None')");
    CHECK(state.bonuses == (std::array<uint8_t, 2>{0, 0x20}));

    // The scripts take a campaign's side for the team that has to win.
    host.runText("x = ScriptCB_GetLastBattleVictory()");
    CHECK(host.global("x").number == -1);
    state.lastWinner = 2;
    host.runText("x = ScriptCB_GetLastBattleVictory()");
    CHECK(host.global("x").number == 2);
    host.runText("ScriptCB_SetLastBattleVictoryValid(nil)");
    CHECK(state.lastWinner == -1);

    // The side in a battle for a planet: the first is the one attacking, but for where the map has it backwards.
    const auto sideOf = [&](const char *galaxy) {
        host.runText(std::string("metagame_state_local = {mJoystickTeams = {1, 2}} metagame_state = ") + galaxy);
        host.runText("ScriptCB_SetMetagameTeams()");
        return state.side;
    };
    CHECK(sideOf("{pickteam = 1}") == 1 && sideOf("{pickteam = 2}") == 2);
    CHECK(sideOf("{pickteam = 1, teamsAreBackwards = 1}") == 2);
    CHECK(sideOf("{pickteam = 2, teamsAreBackwards = 1}") == 1);
    CHECK(host.problems().empty());
}

static const reluva::test::Suite kSuite("zero.unit.shell", {
                                                               {"profile", testProfile},
                                                               {"password", testPassword},
                                                               {"reset", testReset},
                                                               {"saved files", testFiles},
                                                               {"loading zoom", testZoom},
                                                               {"loading settings", testLoadingSettings},
                                                               {"rules", testRules},
                                                           });
