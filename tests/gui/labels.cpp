// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The labels the launcher shows that come from the engines or its shared
// settings, rather than its own drawing code, are in Title Case
// (gui/title_case.h); tools/check-labels.py checks the drawing code's.

#include "audio/mixer.h"
#include "engines/hosted_machine.h"
#include "engines/registry.h"
#include "gui/game_metadata.h"
#include "gui/launcher_parts.h"
#include "gui/title_case.h"
#include "common/settings.h"

#include "tests/support/test.h"

#include <algorithm>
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
// players: the testbed, and NFS III's split screen.
void testDrivingGames(const std::filesystem::path &) {
    const std::set<std::string> driving = {"age/mm2", "nfs/nfs2se", "nfs/nfs3", "testbed/testbed"};
    const std::set<std::string> twoPlayers = {"nfs/nfs3", "testbed/testbed"};
    for (const auto &[engineId, gameId] : metadata::games())
        if (const MetaEngine *engine = findEngine(engineId)) {
            const auto caps = engine->gameplayCapabilities(gameId);
            if (caps.drivingControls != (driving.count(engineId + "/" + gameId) != 0))
                test::fail(engineId + "/" + gameId + ": drivingControls isn't as expected");
            if (caps.localPlayers != (twoPlayers.count(engineId + "/" + gameId) ? 2 : 1))
                test::fail(engineId + "/" + gameId + ": localPlayers isn't as expected");
        }
}

// The machine's rows (engines/hosted_machine.h) where a game's engine hosts
// it on Reluva's Windows, and nowhere else; each as the shared one, but for
// its tooltip, which says what the host's RDTSC lets the clock reach.
void testHostedMachine(const std::filesystem::path &tmp) {
    const std::set<std::string> hosts = {"legoisland", "netimmerse", "scoobydoo", "sith", "windows"};
    const std::vector<GameOption> shared = hostedMachineOptions(TimeStampCount::kByClock);
    std::set<std::string> offering;
    for (const auto &[engineId, gameId] : metadata::games()) {
        const MetaEngine *engine = findEngine(engineId);
        if (!engine)
            continue;
        std::vector<GameOption> rows = engine->engineOptions();
        for (GameOption &row : engine->options(gameId, tmp))
            rows.push_back(std::move(row));
        size_t found = 0;
        for (const GameOption &row : rows)
            for (const GameOption &own : shared)
                if (row.key == own.key) {
                    ++found;
                    if (row.label != own.label || row.text != own.text || row.choices != own.choices)
                        test::fail(engineId + "/" + gameId + ": " + row.key + " isn't the shared row");
                }
        if (found == shared.size())
            offering.insert(engineId);
        else if (found)
            test::fail(engineId + "/" + gameId + ": some of the machine's rows, not all");
    }
    for (const std::string &engineId : hosts)
        if (findEngine(engineId) && !offering.count(engineId))
            test::fail(engineId + " doesn't offer the machine's rows");
    for (const std::string &engineId : offering)
        if (!hosts.count(engineId))
            test::fail(engineId + " offers the machine's rows; add it to the hosts here and to its docs");
}

// Every row's new fields as the launcher can draw them: a slider's default
// one of its steps, a choice's tooltip for a choice it has, and a
// requirement naming a row of the same page level with its values.
void checkFields(const std::string &who, const std::vector<GameOption> &rows) {
    const auto findRow = [&](const std::string &key) -> const GameOption * {
        for (const std::vector<GameOption> *list : {&rows, &launcher_parts::sharedSettings()})
            for (const GameOption &row : *list)
                if (row.key == key)
                    return &row;
        return nullptr;
    };
    for (const GameOption &row : rows) {
        const std::string name = who + ": " + row.label;
        if (row.slider) {
            const GameOption::Slider &s = *row.slider;
            if (s.step < 1 || s.lowest >= s.highest || s.defaultValue < s.lowest || s.defaultValue > s.highest ||
                (s.defaultValue - s.lowest) % s.step)
                test::fail(name + ": a slider's range, step or default isn't one it can show");
            if (!row.choices.empty() || row.text)
                test::fail(name + ": a slider with choices or text");
        }
        for (const auto &[value, tip] : row.choiceTooltips)
            if (tip.empty() ||
                std::none_of(row.choices.begin(), row.choices.end(), [&](const auto &c) { return c.first == value; }))
                test::fail(name + ": a tooltip for \"" + value + "\", which isn't one of its choices");
        if (!row.requirement)
            continue;
        const GameOption::Requirement &r = *row.requirement;
        const GameOption *other = findRow(r.key);
        if (!other || other == &row) {
            test::fail(name + ": requires " + r.key + ", which its page doesn't offer");
            continue;
        }
        const auto offered = [&](const std::string &value) {
            return std::any_of(other->choices.begin(), other->choices.end(),
                               [&](const auto &c) { return c.first == value; });
        };
        if (r.reason.empty() || r.offWhen.empty() || other->choices.empty() ||
            r.whenUnset != other->choices.front().first || !std::all_of(r.offWhen.begin(), r.offWhen.end(), offered))
            test::fail(name + ": its requirement on " + r.key + " isn't of that row's choices and default");
    }
}

void testFields(const std::filesystem::path &tmp) {
    checkFields("shared settings", launcher_parts::sharedSettings());
    std::set<std::string> engines;
    for (const auto &[engineId, gameId] : metadata::games()) {
        const MetaEngine *engine = findEngine(engineId);
        if (!engine)
            continue;
        if (engines.insert(engineId).second)
            checkFields(engineId, engine->engineOptions());
        // A game's own rows have no sliders (the launcher draws none there).
        const std::vector<GameOption> own = engine->options(gameId, tmp);
        checkFields(engineId + "/" + gameId, own);
        for (const GameOption &row : own)
            if (row.slider)
                test::fail(engineId + "/" + gameId + ": " + row.label + " is a slider among a game's own rows");
    }
}

// A slider's stored value read back, and a requirement's test.
void testSliderAndRequirement(const std::filesystem::path &) {
    const GameOption::Slider volume{0, 200, 5, 100, "%"};
    CHECK(launcher_parts::sliderValue(volume, "") == 100);
    CHECK(launcher_parts::sliderValue(volume, "loud") == 100);
    CHECK(launcher_parts::sliderValue(volume, "50%") == 100);
    CHECK(launcher_parts::sliderValue(volume, "85") == 85);
    CHECK(launcher_parts::sliderValue(volume, "87") == 85);
    CHECK(launcher_parts::sliderValue(volume, "88") == 90);
    CHECK(launcher_parts::sliderValue(volume, "-20") == 0);
    CHECK(launcher_parts::sliderValue(volume, "900") == 200);
    CHECK(launcher_parts::sliderText(volume, 85) == "85%");
    // A range that isn't a whole number of steps keeps to its steps.
    const GameOption::Slider odd{10, 18, 5, 10, ""};
    CHECK(launcher_parts::sliderValue(odd, "18") == 15);
    CHECK(launcher_parts::sliderValue(odd, "12") == 10);
    CHECK(launcher_parts::sliderText(odd, 15) == "15");
    // Ten steps: halfway goes up.
    CHECK(launcher_parts::sliderValue({0, 100, 10, 0, ""}, "45") == 50);

    const GameOption::Requirement r{"cpu", "legacy", {"legacy"}, "why"};
    const std::string legacy = "legacy";
    const std::string k6 = "k6";
    CHECK(launcher_parts::requirementOff(r, nullptr));
    CHECK(launcher_parts::requirementOff(r, &legacy));
    CHECK(!launcher_parts::requirementOff(r, &k6));
    const GameOption::Requirement unsetOn{"cpu", "k6", {"legacy"}, "why"};
    CHECK(!launcher_parts::requirementOff(unsetOn, nullptr));
}

// Master Volume, and every game's music, speech and effects volumes, are
// sliders over settings::volume's range; Surround is a choice of
// audio::surroundFromSetting's values, under Advanced.
void testMasterVolume(const std::filesystem::path &) {
    const auto find = [](const char *key) -> const GameOption * {
        for (const GameOption &row : launcher_parts::sharedSettings())
            if (row.key == std::string(key))
                return &row;
        return nullptr;
    };
    for (const char *key :
         {settings::kMasterVolume, settings::kMusicVolume, settings::kSpeechVolume, settings::kEffectsVolume}) {
        const GameOption *volume = find(key);
        CHECK(volume && volume->slider && volume->choices.empty());
        if (volume && volume->slider) {
            CHECK(volume->slider->lowest == 0 && volume->slider->highest == 200 && volume->slider->defaultValue == 100);
            CHECK(volume->slider->unit == "%");
        }
    }
    const GameOption *surround = find(settings::kSurround);
    CHECK(surround && surround->advanced && surround->choices.size() == 4);
    if (surround)
        for (const auto &[value, label] : surround->choices)
            CHECK((audio::surroundFromSetting(value) == audio::Surround::kOff) == (value == "off"));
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
                                                               {"the hosted machine", testHostedMachine},
                                                               {"rows' fields", testFields},
                                                               {"sliders and requirements", testSliderAndRequirement},
                                                               {"master volume", testMasterVolume},
                                                           });
