// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The labels the launcher shows that come from the engines or its shared
// settings, rather than its own drawing code, are in Title Case
// (gui/title_case.h); tools/check-labels.py checks the drawing code's.

#include "engines/registry.h"
#include "gui/game_metadata.h"
#include "gui/launcher_parts.h"
#include "gui/title_case.h"

#include "tests/support/test.h"

#include <filesystem>
#include <set>
#include <string>
#include <vector>

using namespace reluva;

namespace {

// The same cases as check-labels.py's CASES, so the two rules stay alike.
void testRule(const std::filesystem::path &) {
    const struct {
        const char *label;
        const char *wanted;
    } cases[] = {
        {"Backup and restore", "Backup and Restore"},
        {"add to favourites", "Add to Favourites"},
        {"Sort by", "Sort By"},
        {"Back up saves", "Back up Saves"},
        {"Back Up Saves", "Back Up Saves"},
        {"Live force-feedback recovery", "Live Force-Feedback Recovery"},
        {"Re-arm physical capture", "Re-arm Physical Capture"},
        {"Window title: language", "Window Title: Language"},
        {"Native controls (experimental)", "Native Controls (Experimental)"},
        {"High Color (16-bit)", "High Color (16-bit)"},
        {"2x where it fits, else 1x", "2x Where It Fits, Else 1x"},
        {"Open reluva.ini", "Open reluva.ini"},
        {"Delete profile...", "Delete Profile..."},
        {"The game's own controls", "The Game's Own Controls"},
        {"Stop the music of the island", "Stop the Music of the Island"},
        {"60 a second", "60 a Second"},
        {"Show ctest's output", "Show ctest's Output"},
        {"", ""},
    };
    for (const auto &c : cases)
        if (labels::titleCase(c.label) != c.wanted)
            test::fail(std::string("\"") + c.label + "\" gives \"" + labels::titleCase(c.label) + "\", not \"" +
                       c.wanted + "\"");
}

void checkOptions(const std::string &who, const std::vector<GameOption> &options) {
    for (const GameOption &option : options) {
        if (labels::titleCase(option.label) != option.label)
            test::fail(who + ": setting \"" + option.label + "\" should be \"" + labels::titleCase(option.label) +
                       "\"");
        for (const auto &[value, shown] : option.choices)
            if (labels::titleCase(shown) != shown)
                test::fail(who + ": " + option.label + "'s choice \"" + shown + "\" should be \"" +
                           labels::titleCase(shown) + "\"");
    }
}

void testShared(const std::filesystem::path &) {
    checkOptions("shared settings", launcher_parts::sharedSettings());
}

// Each built engine's settings, and each of its games' settings and
// actions, for every game with a details record (which every game has).
void testEngines(const std::filesystem::path &tmp) {
    std::set<std::string> engines;
    for (const auto &[engineId, gameId] : metadata::games()) {
        const MetaEngine *engine = findEngine(engineId);
        if (!engine)
            continue;
        if (engines.insert(engineId).second)
            checkOptions(engineId, engine->engineOptions());
        checkOptions(engineId + "/" + gameId, engine->options(gameId, tmp));
        for (const InputAction &action : engine->inputActions(gameId))
            if (labels::titleCase(action.label) != action.label)
                test::fail(engineId + "/" + gameId + ": action \"" + action.label + "\" should be \"" +
                           labels::titleCase(action.label) + "\"");
    }
}

// A setting's dropdown has each value once: the level above's is the
// entry that follows it, not a second one that sets the same value here.
void testSettingEntries(const std::filesystem::path &) {
    GameOption option;
    option.choices = {{"0", "Off"}, {"1", "On"}};
    auto texts = [](const std::vector<launcher_parts::SettingEntry> &entries) {
        std::string out;
        for (const auto &e : entries)
            out += (out.empty() ? "" : "|") + e.text + (e.inherit ? "*" : "");
        return out;
    };
    CHECK(texts(launcher_parts::settingEntries(option, "0", "Off (default)")) == "Off (default)*|On");
    CHECK(texts(launcher_parts::settingEntries(option, "1", "On (every game's)")) == "Off|On (every game's)*");
    // A value that's no longer a choice, from an older reluva.ini.
    CHECK(texts(launcher_parts::settingEntries(option, "2", "2 (engine's)")) == "2 (engine's)*|Off|On");
}

// A player's controller labels: no number when the game has one player.
void testControllerLabels(const std::filesystem::path &) {
    for (int players = 1; players <= 2; ++players)
        for (int player = 0; player < players; ++player) {
            const auto l = launcher_parts::controllerLabels(player, players);
            for (const auto &label : {l.profile, l.controller, l.pedals, l.shifter, l.transmission})
                if (labels::titleCase(label) != label)
                    test::fail("\"" + label + "\" should be \"" + labels::titleCase(label) + "\"");
        }
    CHECK(launcher_parts::controllerLabels(0, 1).controller == "Controller");
    CHECK(launcher_parts::controllerLabels(0, 1).profile == "Controller Profile");
    CHECK(launcher_parts::controllerLabels(1, 2).controller == "Player 2 Controller");
    CHECK(launcher_parts::controllerLabels(0, 2).pedals == "Player 1 Pedals");
}

// Player 2 only where a game has two local players, driving controls only
// where a game uses them and not at Every Game; both while a value is saved.
void testControllerScope(const std::filesystem::path &) {
    GameplayCapabilities plain;
    GameplayCapabilities driving;
    driving.drivingControls = true;
    GameplayCapabilities twoPlayers;
    twoPlayers.localPlayers = 2;
    auto scope = launcher_parts::controllerScope({plain}, true, {});
    CHECK(scope.players == 1 && !scope.driving);
    scope = launcher_parts::controllerScope({plain, driving}, true, {});
    CHECK(scope.players == 1 && scope.driving);
    scope = launcher_parts::controllerScope({plain, driving}, false, {});
    CHECK(!scope.driving);
    scope = launcher_parts::controllerScope({twoPlayers}, true, {});
    CHECK(scope.players == 2);
    scope = launcher_parts::controllerScope({plain}, false, {{"pedal_device", "pad"}});
    CHECK(scope.driving && scope.players == 1);
    scope = launcher_parts::controllerScope({plain}, false, {{"controller_device_2", "pad"}});
    CHECK(scope.players == 2 && !scope.driving);
    scope = launcher_parts::controllerScope({plain}, false, {{"shifter_position_3_p2", "0,1"}});
    CHECK(scope.players == 2 && scope.driving);
    scope = launcher_parts::controllerScope({plain}, false, {{"controller_device", "pad"}, {"pedal_device", ""}});
    CHECK(scope.players == 1 && !scope.driving);
}

// The games that use pedals and a shifter say so: NFS and Midtown Madness 2,
// and the testbed, which shows two players' devices to check them. Two
// players: the testbed, NFS III's split screen, and the platformer's games
// played together.
void testDrivingGames(const std::filesystem::path &) {
    const std::set<std::string> driving = {"age/mm2", "nfs/nfs2se", "nfs/nfs3", "testbed/testbed"};
    const std::set<std::string> twoPlayers = {"nfs/nfs3", "testbed/testbed"};
    for (const auto &[engineId, gameId] : metadata::games())
        if (const MetaEngine *engine = findEngine(engineId)) {
            const auto caps = engine->gameplayCapabilities(gameId);
            const bool together = twoPlayers.count(engineId + "/" + gameId) || engineId == "platformer";
            if (caps.drivingControls != (driving.count(engineId + "/" + gameId) != 0))
                test::fail(engineId + "/" + gameId + ": drivingControls isn't as expected");
            if (caps.localPlayers != (together ? 2 : 1))
                test::fail(engineId + "/" + gameId + ": localPlayers isn't as expected");
        }
}

} // namespace

static const reluva::test::Suite kSuite("gui.unit.labels", {
                                                               {"the rule", testRule},
                                                               {"shared settings", testShared},
                                                               {"engines", testEngines},
                                                               {"setting entries", testSettingEntries},
                                                               {"controller labels", testControllerLabels},
                                                               {"controller settings shown", testControllerScope},
                                                               {"driving games", testDrivingGames},
                                                           });
