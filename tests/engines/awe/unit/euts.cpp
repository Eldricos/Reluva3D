// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Evil Under the Sun: where its rules differ from Orient Express's, on
// tables and states made here.

#include "engines/awe/euts/euts.h"
#include "engines/awe/euts/script.h"
#include "engines/awe/formats/savegame.h"
#include "engines/awe/formats/tables.h"
#include "engines/awe/game/conditions.h"
#include "engines/awe/game/dialogue.h"
#include "engines/awe/games.h"
#include "engines/awe/render/lighting.h"
#include "tests/support/test.h"

#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::awe;

namespace {

void testDialogueTables() {
    // Act03.txt's first row: no Act column, the recording named at the end.
    const std::string table = "Name\tCon.\tThr.\tNest\tSpeaker\tTarget\tLine\tLine Translation\tCondition\tRepeat\t"
                              "Prevent\tEvent\tPovent\tDuration\tOptional\tNotes\tName01\tName02\n"
                              "MOVAct03\ta\ta\tb\tpoirot\t0\tYou have met the rest.\t0\t0\t0\t0\t"
                              "scene poirot.flat_cutshot02 -1 0\t0\t0\t0\t0\tMOVAct03\t02\n";
    DialogueBook book;
    book.tables = euts::game().dialogue;
    book.add(parseTable(table));
    const std::vector<const DialogueLine *> lines = book.conversation("movact03");
    CHECK(lines.size() == 1);
    if (lines.size() != 1)
        return;
    const DialogueLine &l = *lines[0];
    CHECK(l.act == "ma" && l.part == "a" && l.thread == "a" && l.nest == "b" && l.speaker == "poirot");
    CHECK(l.text == "You have met the rest." && l.event == "scene poirot.flat_cutshot02 -1 0" && l.target.empty());
    CHECK(l.voiceFile() == "sound/vo/movact0302.wav");
}

void testTalkCondition() {
    // Its "talk <name> <code>": the act the one its tables give the name.
    GameState state;
    state.talks[talkKey("2ahintro", "2a", 0, 0)] = TalkProgress{1, -1};
    state.partTold = [](const std::string &name, const std::string &act, int part) {
        return name == "com_office" && act == "ca" && part == 22;
    };
    CHECK(testCondition("talk 2ahintro aa", state));
    CHECK(!testCondition("talk 2ahintro ab", state));
    CHECK(testCondition("talk com_office w", state));
    CHECK(!testCondition("talk com_office a", state));
}

void testActCondition() {
    // Its acts are numbers alone, their letters all 1.
    GameState state;
    state.game = &euts::game();
    state.act = "05";
    CHECK(testCondition("act >04", state) && testCondition("act 5", state) && testCondition("act 05", state));
    CHECK(!testCondition("act >05", state) && !testCondition("act <05", state) && testCondition("act <07", state));
    state.act = "01b";
    CHECK(testCondition("act 1", state) && testCondition("act 01a", state) && !testCondition("act >01a", state));
    // Orient Express's tells them.
    state.game = nullptr;
    state.act = "06b";
    CHECK(testCondition("act >06a", state) && !testCondition("act 06", state));
}

void testShuffle() {
    GameState state;
    state.partTold = [](const std::string &name, const std::string &, int part) {
        return name == "gen_hints" && part != 2;
    };
    std::string then;
    CHECK(euts::verb(state, {"shuffle", "gen_hints", "a", "3"}, then) && then == "talk gen_hints c");
    // All heard: any of them.
    state.partTold = [](const std::string &, const std::string &, int) { return true; };
    CHECK(euts::verb(state, {"shuffle", "gen_hints", "b", "2"}, then) &&
          (then == "talk gen_hints b" || then == "talk gen_hints c"));
    CHECK(!euts::verb(state, {"talk", "gen_hints", "a"}, then));
}

void testSaves() {
    // ACTI with the long load scripts and three completion cells: 4,170
    // bytes with its tag (0x414052), 1,536 more than Orient Express's.
    const SaveLayout layout = euts::game().saves.layout;
    SaveGame s;
    s.act.preLoad = std::string(400, 'p');
    s.act.completion = "talk 3mfh a";
    s.act.completion3 = "has typewriter";
    s.act.music = "day";
    s.act.timeOfDay = 1;
    s.act.moving = 1;
    const std::vector<uint8_t> theirs = writeSaveGame(s);
    const std::vector<uint8_t> ours = writeSaveGame(s, layout);
    CHECK(ours.size() == theirs.size() + 1536);
    SaveGame back;
    CHECK(!readSaveGame(ours, back, layout));
    CHECK(back.act.preLoad == s.act.preLoad && back.act.completion3 == "has typewriter" && back.act.music == "day");
    CHECK(back.act.timeOfDay == 1 && back.act.moving == 0 && back.act.event.empty());
}

void testNightLights() {
    // A light and a night light outdoors: by day the first, in the
    // evening the second; late at night is day indoors and out.
    auto whole = [](uint32_t v) {
        Ac2Value a;
        a.raw = v;
        return a;
    };
    Ac2Scene scene;
    scene.records.push_back({"OUTD", {{"value", whole(1)}}, {}});
    scene.records.push_back({"LITE", {{"type", whole(3)}}, {}});
    scene.records.push_back({"LITE", {{"type", whole(1)}, {"1024", whole(1)}}, {}});
    GameState state;
    state.game = &euts::game();
    SceneLighting lit = sceneLighting(scene, state);
    CHECK(lit.lights.size() == 1 && lit.lights[0].type == SceneLight::Type::kDirectional);
    state.values["time"] = 1;
    lit = sceneLighting(scene, state);
    CHECK(lit.lights.size() == 1 && lit.lights[0].type == SceneLight::Type::kPoint);
    state.values["time"] = 2;
    CHECK(!nightLighting(scene, 2, false) && nightLighting(scene, 2));
}

} // namespace

static const reluva::test::Suite
    kSuite("awe.unit.euts", {
                                {"dialogue tables", [](const std::filesystem::path &) { testDialogueTables(); }},
                                {"talk condition", [](const std::filesystem::path &) { testTalkCondition(); }},
                                {"act condition", [](const std::filesystem::path &) { testActCondition(); }},
                                {"night lights", [](const std::filesystem::path &) { testNightLights(); }},
                                {"saves", [](const std::filesystem::path &) { testSaves(); }},
                                {"shuffle", [](const std::filesystem::path &) { testShuffle(); }},
                            });
