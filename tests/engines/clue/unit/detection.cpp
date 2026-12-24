// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Clue engine's unit tests: finding the game, and what the launcher is
// told of it. Clue.exe tells the version (here a stand-in, not a known
// release's), and the language's files the language: the UK's alone have
// Sounds/end turn.wav. An install has one language in Data/Classic, the CD
// both in Data/US and Data/UK.

#include "common/detection.h"
#include "common/input_actions.h"
#include "engines/clue/game_data.h"
#include "engines/registry.h"
#include "tests/engines/clue/support.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

// Every control in Game Controls: the view's moves and faster, the pointer
// with the one button the game uses, Esc and Enter. They're all read on the
// board at once, so one conflict scope, and no two share a default input.
void testGameControls(const std::filesystem::path &) {
    const MetaEngine *clue = findEngine("clue");
    CHECK(clue != nullptr);
    if (!clue)
        return;
    for (const char *game : {"clue", "clue-uk"}) {
        const std::vector<InputAction> actions = clue->inputActions(game);
        std::vector<std::string> ids;
        for (const InputAction &action : actions) {
            ids.push_back(action.id);
            CHECK(action.conflictContext == "clue" && !action.defaultBindings.empty());
        }
        CHECK(ids == (std::vector<std::string>{"camera_left", "camera_right", "camera_up", "camera_down", "camera_fast",
                                               "pointer_left", "pointer_right", "pointer_up", "pointer_down",
                                               "left_click", "escape", "enter"}));
        for (size_t a = 0; a < actions.size(); ++a)
            for (size_t b = a + 1; b < actions.size(); ++b)
                for (const std::string &x : actions[a].defaultBindings)
                    for (const std::string &y : actions[b].defaultBindings)
                        if (input::bindingsConflict(x, y))
                            test::fail(actions[a].id + " and " + actions[b].id + " share " + x);
    }
    CHECK(clue->inputActions("unknown").empty());
}

std::string found(const std::filesystem::path &dir) {
    const MetaEngine *clue = findEngine("clue");
    if (!clue)
        return "(no engine)";
    std::string out;
    for (const DetectedGame &g : clue->detect(dir))
        out += (out.empty() ? "" : " | ") + g.gameId + " " + g.language + " " + g.description;
    return out;
}

void testDetection(const std::filesystem::path &tmp) {
    const std::vector<uint8_t> exe = {'M', 'Z'};
    const std::vector<uint8_t> wav = {'R', 'I', 'F', 'F'};
    const auto us = tmp / "us";
    const auto uk = tmp / "uk";
    const auto cd = tmp / "cd";
    const auto none = tmp / "none";
    test::writeFile(us / "Clue.exe", exe);
    test::writeFile(us / "Data" / "Classic" / "Sounds" / "turn_MS.wav", wav);
    test::writeFile(uk / "CLUE.EXE", exe);
    test::writeFile(uk / "Data" / "Classic" / "Sounds" / "End Turn.WAV", wav); // in any case
    test::writeFile(cd / "Clue.exe", exe);
    test::writeFile(cd / "Data" / "US" / "Sounds" / "turn_MS.wav", wav);
    test::writeFile(cd / "Data" / "UK" / "Sounds" / "end turn.wav", wav);
    test::writeFile(none / "Data" / "Classic" / "Sounds" / "end turn.wav", wav); // no Clue.exe
    CHECK(found(us) == "clue en Clue: Murder at Boddy Mansion (unknown release)");
    CHECK(found(uk) == "clue-uk en-gb Cluedo: Murder at Blackwell Grange (unknown release)");
    CHECK(found(cd) == "clue en Clue: Murder at Boddy Mansion (unknown release) | "
                       "clue-uk en-gb Cluedo: Murder at Blackwell Grange (unknown release)");
    CHECK(found(none).empty());
}

// The music is the CD's tracks: missing until they're ripped into the game's
// folder, as wav or mp3.
void testMissingMusic(const std::filesystem::path &tmp) {
    const MetaEngine *clue = findEngine("clue");
    if (!clue)
        return test::fail("clue isn't registered");
    const auto game = tmp / "game";
    test::writeFile(game / "Clue.exe", {'M', 'Z'});
    test::writeFile(game / "Data" / "Classic" / "Sounds" / "turn_MS.wav", {'R', 'I', 'F', 'F'});
    CHECK(clue->missingContent("clue", game).find("cue-rip") != std::string::npos);
    test::writeFile(game / "Track03.MP3", {'I', 'D', '3'});
    CHECK(clue->missingContent("clue", game).empty());
}

// The import: an install or the CD copied whole, a plan for each of the
// CD's languages, the US game first. The patch's own files can't be made
// here (it's known by its Clue.exe's hash), so only what isn't it, and
// Cluedo is offered it as Clue is. A copy of the CD patched for Clue has the
// patch's dialogInfo.res, the US game's, beside Clue.exe: Cluedo there
// still reads its own.
void testImport(const std::filesystem::path &tmp) {
    const MetaEngine *clue = findEngine("clue");
    if (!clue)
        return test::fail("clue isn't registered");
    const auto cd = tmp / "cd";
    test::writeFile(cd / "Clue.exe", {'M', 'Z'});
    test::writeFile(cd / "Data" / "US" / "Sounds" / "turn_MS.wav", {'R', 'I', 'F', 'F'});
    test::writeFile(cd / "Data" / "UK" / "Sounds" / "end turn.wav", {'R', 'I', 'F', 'F'});
    std::vector<ImportPlan> plans = clue->planImport(cd);
    CHECK(plans.size() == 2);
    if (plans.size() != 2)
        return;
    CHECK(plans[0].game.gameId == "clue" && plans[0].files.size() == 3 && plans[0].addPatchLabel == "Add Patch...");
    CHECK(plans[1].game.gameId == "clue-uk" && plans[1].addPatchLabel == "Add Patch...");
    CHECK(importLanguageChoices(plans) == std::vector<size_t>({0, 1}));
    std::string message;
    CHECK(!clue->addToImport(plans[0], cd, message) && message.find("2.2") != std::string::npos);
    const auto unpatched = tmp / "unknown";
    test::writeFile(unpatched / "Clue.exe", {'M', 'Z'});
    CHECK(!clue->addToImport(plans[0], unpatched / "Clue.exe", message));
    CHECK(!clue->addToImport(plans[1], unpatched, message) && message.find("2.2 patch") != std::string::npos);
    CHECK(!runImport(plans[0], tmp / "copied", nullptr));
    CHECK(found(tmp / "copied") == found(cd));
    // An unknown release isn't offered the patch.
    CHECK(clue->addons("clue", cd).patch == AddonStatus::kUnsupported);
    CHECK(clue->planImport(tmp / "missing").empty());

    test::writeFile(cd / "dialogInfo.res", {'U', 'S', '2', '2'});
    test::writeFile(cd / "Data" / "US" / "dialogInfo.res", {'U', 'S'});
    test::writeFile(cd / "Data" / "UK" / "dialogInfo.res", {'U', 'K'});
    for (const auto &[language, expected] : {std::pair{clue::Language::kUS, cd / "dialogInfo.res"},
                                             std::pair{clue::Language::kUK, cd / "Data" / "UK" / "dialogInfo.res"}}) {
        clue::GameData data;
        CHECK(!data.open(cd, language));
        const std::filesystem::path *file = data.find("dialogInfo.res");
        CHECK(file && *file == expected);
    }
}

// Verify Game Files reads each of the data's files with the game's own
// readers: a whole install passes, and a damaged drive, layout or level
// is named, as is one missing.
void testVerify(const std::filesystem::path &tmp) {
    const MetaEngine *clue = findEngine("clue");
    if (!clue)
        return test::fail("clue isn't registered");
    const auto game = tmp / "game";
    const auto data = game / "Data" / "Classic";
    test::writeFile(game / "Clue.exe", {'M', 'Z'});
    test::writeFile(game / "dialogInfo.res", clue::testing::resiFile());
    test::writeFile(data / "Levels" / "clue.lvl", clue::testing::levelFile({}, {}));
    test::writeFile(data / "Resource" / "c_scarlet.res",
                    clue::testing::drive({{"Imsidlee_01", clue::testing::image200()}}));
    test::writeFile(data / "Resource" / "c_scarlet.a",
                    clue::testing::drive({{"Ascarlet", clue::testing::animation(true)}}));
    CHECK(!clue->verifyGameFiles("clue", game));

    test::writeFile(data / "Resource" / "c_scarlet.a", {'D', 'D'});
    const Error drive = clue->verifyGameFiles("clue", game);
    CHECK(drive && drive.message.find("c_scarlet.a") != std::string::npos);
    test::writeFile(data / "Resource" / "c_scarlet.a",
                    clue::testing::drive({{"Ascarlet", clue::testing::animation(true)}}));
    test::writeFile(game / "dialogInfo.res", {'R', 'E', 'S', 'I'});
    const Error layout = clue->verifyGameFiles("clue", game);
    CHECK(layout && layout.message.find("dialogInfo.res") != std::string::npos);
    std::filesystem::remove(game / "dialogInfo.res");
    std::filesystem::remove(data / "Levels" / "clue.lvl");
    const Error missing = clue->verifyGameFiles("clue", game);
    CHECK(missing && missing.message.find("dialogInfo.res") != std::string::npos &&
          missing.message.find("clue.lvl") != std::string::npos);
    CHECK(clue->verifyGameFiles("clue", tmp / "none"));
}

} // namespace

static const reluva::test::Suite kSuite("clue.unit.detection",
                                        {
                                            {"detection", [](const std::filesystem::path &tmp) { testDetection(tmp); }},
                                            {"missing music", testMissingMusic},
                                            {"import", testImport},
                                            {"verify game files", testVerify},
                                            {"game controls", testGameControls},
                                        });
