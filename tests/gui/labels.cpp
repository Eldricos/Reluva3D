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

} // namespace

static const reluva::test::Suite kSuite("gui.unit.labels", {
                                                               {"the rule", testRule},
                                                               {"shared settings", testShared},
                                                               {"engines", testEngines},
                                                               {"setting entries", testSettingEntries},
                                                           });
