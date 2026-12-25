// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The menus, with pictures and keys made up here: agents, briefings, the
// menu in a mission with the settings, and messages.

#include "engines/jedi/menus/agent_menu.h"
#include "engines/jedi/menus/briefing_menu.h"
#include "engines/jedi/menus/mission_menu.h"
#include "tests/engines/jedi/menus.h"
#include "tests/support/test.h"

#include <optional>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

// Where a line of the agents' list and of the missions' is, left of its letters.
constexpr int kAgentsX = 21;
constexpr int kMissionsX = 171;
int lineAt(int line) {
    return 30 + 4 + line * 8;
}

/** The menus' files, and a player to do things in them. */
struct Table {
    explicit Table(const std::filesystem::path &dir) : screen(player, files) {
        makeDarkForces(dir);
        makeMenus(dir);
        CHECK(!files.open(dir) && !screen.open());
        screen.useColors();
    }

    GameFiles files;
    MenuPlayer player;
    MenuScreen screen;
};

const std::vector<LevelEntry> kMissions = {{"One", "one"}, {"Two", "two"}, {"Three", "three"}};

void testNewAgents(const std::filesystem::path &tmp) {
    Table table(tmp);
    MenuPlayer &player = table.player;
    Agents agents;
    // With nobody there the first name is asked for at once. One of blanks isn't taken.
    player.look([&] { CHECK(player.at(200, 130) == 35 && player.at(101, 86) == 0); })
        .type("  ")
        .press({key::kReturn})
        .look([&] { CHECK(agents[0].empty() && player.at(200, 130) == 32); })
        .press({'n'})
        .type("bobby")
        .press({key::kBackspace})
        .look([&] { CHECK(player.at(103 + 4 * 6 - 2, 87) == kNameColor && player.at(103 + 4 * 6 + 1, 87) == 0); })
        .press({key::kReturn})
        .press({'n'})
        .type("Carol, whose name is too long")
        .press({key::kKpEnter})
        .press({'n'})
        .type("Nobody")
        .press({key::kEscape})
        .press({'n'})
        .type("Alice")
        .press({key::kReturn})
        .look([&] { CHECK(player.at(kAgentsX, lineAt(0)) == kBarColor && player.at(kAgentsX, lineAt(1)) == 32); })
        .press({'b'});
    // They're in the list by name, whatever case, and in the file as they came.
    const std::optional<size_t> chosen = AgentMenu(table.screen, agents, kMissions).choose(0);
    CHECK(chosen == size_t(2) && player.idle());
    CHECK(agents[0].name() == "bobb" && agents[1].name() == "Carol, whose name " && agents[2].name() == "Alice");
    CHECK(agents[3].empty());
}

void testAgentMenu(const std::filesystem::path &tmp) {
    Table table(tmp);
    MenuPlayer &player = table.player;
    Agents agents;
    for (size_t i = 0; i < agents.size(); ++i)
        agents[i].start(std::string(1, char('n' - i)));
    agents[13].setReached(3); // "a", the first in the list
    agents[13].setMission(9);
    agents[12].setReached(2);
    player
        .look([&] {
            // The mission chosen is one there is.
            CHECK(player.at(kAgentsX, lineAt(0)) == kBarColor && player.at(kMissionsX, lineAt(2)) == kUnfocusedColor);
            CHECK(player.at(24, lineAt(0) + 3) == kChosenColor && player.at(24, lineAt(1) + 3) == kLineColor);
            // How hard the two before it were.
            CHECK(player.at(281, 37) == 81 && player.at(281, 45) == 81 && player.at(281, 53) == kUnfocusedColor);
        })
        .press({key::kUp, key::kTab, key::kUp, key::kUp, key::kUp, key::kDown})
        .look([&] {
            CHECK(agents[13].mission() == 2 && player.at(kMissionsX, lineAt(1)) == kBarColor);
            CHECK(player.at(kAgentsX, lineAt(0)) == kUnfocusedColor);
        })
        // With no room for one more there's nothing to be asked.
        .press({'n', 'r', 'n', 'r', 'y'})
        .look([&] {
            CHECK(agents[13].empty() && !agents[12].empty() && player.at(12, 182) == 40);
            CHECK(player.at(kAgentsX, lineAt(0)) == kBarColor);
        })
        // The mouse chooses in both lists, from the top of a line's bar; what's
        // below the lines does nothing.
        .click(30, lineAt(12) - 1)
        .click(30, lineAt(13) - 1)
        .look([&] { CHECK(player.at(kAgentsX, lineAt(12)) == kBarColor); })
        .click(30, lineAt(12) - 2)
        .look([&] { CHECK(player.at(kAgentsX, lineAt(11)) == kBarColor); })
        .click(30, lineAt(12))
        .press({'r', 'y'})
        .look([&] { CHECK(agents[0].empty() && player.at(kAgentsX, lineAt(0)) == kBarColor); })
        .click(200, lineAt(1) - 1)
        .look([&] { CHECK(agents[12].mission() == 2); })
        // Leaving has to be meant, and a button let go beside it isn't pressed.
        .press({key::kEscape, key::kEscape})
        .mouse(EventType::kMouseDown, 95, 185)
        .look([&] { CHECK(player.at(100, 185) == 62); })
        .mouse(EventType::kMouseMove, 95, 170)
        .look([&] { CHECK(player.at(100, 185) == 42); })
        .mouse(EventType::kMouseUp, 95, 170)
        .click(135, 185);
    AgentMenu menu(table.screen, agents, kMissions);
    CHECK(menu.choose(13) == size_t(12) && player.idle());

    player.press({'d', 'y'});
    CHECK(!menu.choose(12) && player.idle() && !table.screen.left());
    // Closing the window leaves, from a dialog too.
    player.press({'d'});
    CHECK(!menu.choose(12) && table.screen.left());
}

void testBriefing(const std::filesystem::path &tmp) {
    Table table(tmp);
    MenuPlayer &player = table.player;
    std::vector<uint8_t> data;
    std::vector<Briefing> list;
    CHECK(!table.files.read("BRIEFING.LST", data) && !parseBriefings(data, list) && list.size() == 2);
    BriefingPictures pictures;
    CHECK(pictures.open(table.files, list[0], "three"));
    CHECK(!pictures.open(table.files, list[0], "one"));
    // The row of the text that's the second from the top.
    const auto row = [&] { return player.at(200, 21) - 50; };
    player
        .look([&] {
            CHECK(row() == 1 && player.at(149, 21) == 32 && player.at(150, 21) == 51 && player.at(249, 21) == 51);
            CHECK(player.at(200, 20) == 39 && player.at(200, 159) == 189 && player.at(200, 160) == 32);
            CHECK(player.at(175, 185) == 44 && player.at(215, 185) == 65); // medium
        })
        .press({key::kUp, key::kDown})
        .look([&] { CHECK(row() == 13); })
        .press({key::kPageDown})
        .look([&] { CHECK(row() == 73); })
        .press({key::kPageUp, 'h'})
        .look([&] { CHECK(row() == 1 && player.at(215, 185) == 45 && player.at(255, 185) == 66); })
        // Held for a while, a button for scrolling goes on; off it, it waits.
        .mouse(EventType::kMouseDown, 95, 185)
        .wait(420)
        .look([&] { CHECK(row() == 49); })
        .mouse(EventType::kMouseMove, 95, 100)
        .look([&] { CHECK(row() == 49); })
        .mouse(EventType::kMouseUp, 95, 100)
        .press({'c'});
    BriefingMenu menu(table.screen, pictures, Difficulty::kMedium);
    CHECK(!menu.accept() && player.idle() && menu.difficulty() == Difficulty::kHard);

    // A text that fits doesn't move.
    CHECK(!pictures.open(table.files, list[1], "two"));
    player.press({key::kPageDown}).look([&] { CHECK(player.at(200, 21) == 44); }).press({key::kReturn});
    CHECK(BriefingMenu(table.screen, pictures, Difficulty::kEasy).accept() && player.idle());
}

void testMissionMenu(const std::filesystem::path &tmp) {
    Table table(tmp);
    MenuPlayer &player = table.player;
    GameSettings settings;
    bool changed = false;
    const auto ask = [&](bool goalsReached) {
        const MissionWish wish = MissionMenu(table.screen, goalsReached).ask(settings, changed);
        CHECK(player.idle());
        return wish;
    };
    player.look([&] { CHECK(player.at(15, 185) == 40 && player.at(55, 185) == 0); })
        .press({'n', 'a', 'n', 'q', key::kEscape, key::kEscape});
    CHECK(ask(false) == MissionWish::kPlay);
    player.press({'a', 'y'});
    CHECK(ask(false) == MissionWish::kAbort);
    player.look([&] { CHECK(player.at(15, 185) == 0 && player.at(55, 185) == 41); }).press({'a', 'n', 'y'});
    CHECK(ask(true) == MissionWish::kFinish);
    player.press({'q', 'y'});
    CHECK(ask(false) == MissionWish::kQuit);
    player.press({'c', key::kEscape, 'r'});
    CHECK(ask(false) == MissionWish::kPlay && !changed);
    player.press({'c', key::kRight, 'o', 'r'});
    CHECK(ask(false) == MissionWish::kPlay && changed && settings.screenSize == 3);
}

void testConfiguration(const std::filesystem::path &tmp) {
    Table table(tmp);
    MenuPlayer &player = table.player;
    GameSettings settings;
    // The colour of a row's value.
    const auto value = [&](int row) { return player.at(170, 24 + row * 10); };
    player
        .look([&] {
            const std::vector<int> expected = {105, 123, 118, 110, 129, 119, 120, 119, 133, 131, 133, 133};
            for (int row = 0; row < 12; ++row)
                CHECK(value(row) == expected[size_t(row)]);
            CHECK(player.at(160, 24) == 38 && player.at(160, 34) == 37);
        })
        // Every row down one, but for those there already, and the switches the other way.
        .press({key::kLeft, key::kDown, key::kLeft, key::kDown, key::kLeft, key::kDown, key::kRight})
        .press({key::kDown, key::kLeft, key::kDown, key::kRight, key::kDown, key::kLeft, key::kDown, key::kRight})
        .press({key::kDown, key::kLeft, key::kDown, key::kLeft, key::kDown, key::kLeft, key::kDown, key::kLeft})
        .look([&] {
            CHECK(value(11) == 132 && player.at(160, 134) == 38);
            CHECK(settings.screenSize == 5 && settings.graphicDetail == 1 && settings.shipDetail == 1);
            CHECK(settings.gamma == 1 && settings.mouseSensitivity == 4 && settings.joystick);
            CHECK(!settings.statusDisplay && settings.superShield);
            CHECK(settings.soundVolume == 113 && settings.musicVolume == 85);
            CHECK(settings.cutSceneSoundVolume == 113 && settings.cutSceneMusicVolume == 113);
        })
        // Past the last row it's the first; past the least of a value, nothing.
        .press({key::kDown, key::kUp, key::kUp, key::kUp, key::kUp, key::kUp, key::kUp, key::kUp, key::kUp})
        .look([&] { CHECK(player.at(160, 64) == 38); })
        .press({key::kDown, key::kUp, key::kLeft, key::kLeft, key::kLeft, key::kLeft, key::kLeft})
        .look([&] { CHECK(settings.mouseSensitivity == 0 && value(4) == 124); })
        // The mouse sets a value where it's let go, however far away.
        .mouse(EventType::kMouseDown, 205, 125)
        .look([&] { CHECK(value(10) == 129 && settings.cutSceneSoundVolume == 113); })
        .mouse(EventType::kMouseMove, 400, 0)
        .look([&] { CHECK(value(10) == 133 && settings.cutSceneSoundVolume == 113); })
        .mouse(EventType::kMouseUp, 400, 0)
        .look([&] { CHECK(settings.cutSceneSoundVolume == 127); })
        .click(300, 190)
        // Three steps with the joystick set it up; leaving before turns it off.
        .press({'j'})
        .look([&] { CHECK(player.at(105, 65) == 90); })
        .press({key::kSpace})
        .look([&] { CHECK(player.at(105, 65) == 91); })
        .joystick()
        .look([&] { CHECK(player.at(105, 65) == 92); })
        .press({key::kEscape})
        .look([&] { CHECK(!settings.joystick && value(5) == 119 && player.at(160, 24) == 38); })
        .press({'j'})
        .joystick()
        .joystick()
        .joystick()
        .look([&] { CHECK(settings.joystick && value(5) == 120); })
        .press({key::kReturn});
    CHECK(ConfigurationMenu(table.screen, settings).change() && player.idle());

    // What it shows is what it was told, all volumes there and back.
    for (int volume : {0, 14, 28, 42, 56, 71, 85, 99, 113, 127}) {
        settings.soundVolume = volume;
        player.press({key::kUp, key::kUp, key::kUp, key::kUp, key::kRight, key::kLeft, 'o'});
        CHECK(ConfigurationMenu(table.screen, settings).change());
        CHECK(settings.soundVolume == (volume == 127 ? 113 : volume));
    }
}

void testMessageBox(const std::filesystem::path &tmp) {
    Table table(tmp);
    MenuPlayer &player = table.player;
    // Ten letters fit a line, whose place is 59 wide; a longer word has one of its own.
    const auto written = [&](int column, int line) {
        return player.at(70 + column * 6 + 2, 50 + line * 9 + 2) == kMessageColor;
    };
    player
        .look([&] {
            CHECK(written(0, 0) && written(8, 0) && !written(9, 0));
            CHECK(written(0, 1) && written(3, 1) && !written(4, 1) && written(11, 2) && written(0, 3) &&
                  !written(1, 3));
        })
        .press({'x', key::kReturn});
    MessageBox(table.screen, "one  three four\nabcdefghijkl m", nullptr).run();
    CHECK(player.idle());
}

void testScreen(const std::filesystem::path &tmp) {
    Table table(tmp);
    // Keys are letters, or numbers between angle brackets.
    CHECK(table.screen.isKeyOf('d', 120) && table.screen.isKeyOf(key::kEscape, 120));
    CHECK(!table.screen.isKeyOf('2', 120) && !table.screen.isKeyOf('d', 121));
    CHECK(table.screen.color(MenuColor::kBar) == kBarColor);

    // A menu without all its pictures isn't started.
    writeBytes(tmp / "LFD" / "AGENTMNU.LFD", makeLfd({{"agentmnu.ANIM", makePictures({{}, {}})}}));
    MenuScreen poor(table.player, table.files);
    const Error err = poor.open();
    CHECK(err && err.message.find("agentmnu.ANIM") != std::string::npos);
}

} // namespace

static const Suite kSuite("jedi.unit.menus", {{"new agents", testNewAgents},
                                              {"agent menu", testAgentMenu},
                                              {"briefing", testBriefing},
                                              {"mission menu", testMissionMenu},
                                              {"configuration", testConfiguration},
                                              {"message box", testMessageBox},
                                              {"screen", testScreen}});
