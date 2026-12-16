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
#include "engines/awe/game/script.h"
#include "engines/awe/game/story.h"
#include "engines/awe/games.h"
#include "engines/awe/render/lighting.h"
#include "tests/engines/awe/fixtures.h"
#include "tests/support/test.h"

#include <algorithm>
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

// No voices, no events: each line its length / 15 seconds, at least one.
struct QuietHost : DialogueHost {
    bool playVoice(const std::string &) override { return false; }
    bool voicePlaying() override { return false; }
    void stopVoice() override {}
    std::string readText(const std::string &) override { return {}; }
    std::string sceneName() override { return "beach01"; }
};

std::string dialogueTable(const std::string &rows) {
    return "Name\tCon.\tThr.\tNest\tSpeaker\tTarget\tLine\tLine Translation\tCondition\tRepeat\tPrevent\tEvent\t"
           "Povent\tDuration\tOptional\tNotes\tName01\tName02\n" +
           rows;
}

std::string dialogueRow(const std::string &cells, const std::string &povent = "0", const std::string &event = "0") {
    return cells + "\t0\t0\t0\t0\t" + event + "\t" + povent + "\t0\t0\t0\t0\t0\n";
}

void testDialogueManager() {
    std::string rows = dialogueRow("christine\ta\t1\ta\tchristine\t0\tHello.") +
                       dialogueRow("christine\ta\t1\tb\thastings\t0\tGood morning.") +
                       dialogueRow("christine\ta\t1\tc\tkenneth\t0\tLovely day.") +
                       dialogueRow("christine\ta\ta\ta\tpoirot\t0\tWhere were you?") +
                       dialogueRow("christine\ta\ta\tb\tchristine\t0\tOn the beach.", "interrupt") +
                       dialogueRow("christine\ta\tb\ta\tpoirot\t0\tAnd the bottle?", "0", "walk christine beach01") +
                       dialogueRow("christine\tb\ta\ta\tpoirot\t0\tSomething else.");
    for (int r = 0; r < 5; r++)
        rows += dialogueRow("gen_christine_exit\t" + std::to_string(r) + "\t3\ta\tpoirot\t0\tGood day.");
    GameState state;
    testing::FakeHost scripts;
    QuietHost host;
    DialogueManager d(state, scripts, host);
    d.setGame(euts::game());
    d.book().add(parseTable(dialogueTable(rows)));
    ScriptRunner runner(state, scripts);
    // Until the line or the choices come, then past the pause before a
    // line starts (0.4 seconds).
    auto wait = [&](const std::string &text) {
        for (int i = 0; i < 200 && !(text.empty() ? d.choosing() : d.line() && d.line()->text == text); i++)
            d.update(0.05f);
        for (int i = 0; i < 9; i++)
            d.update(0.05f);
        return text.empty() ? d.choosing() : d.line() && d.line()->text == text;
    };
    // Hastings a player, coloured 8, leaving the others' alternating as it
    // was: Kenneth after Christine is 10 (0x43cdd0).
    CHECK(d.talk(runner, "christine", 0, -1, -1, true, -1, true, true));
    CHECK(d.boxHeight() == 160 && d.window() == 0);
    CHECK(wait("Hello.") && d.colour() == 9);
    CHECK(wait("Good morning.") && d.colour() == 8);
    CHECK(wait("Lovely day.") && d.colour() == 10);
    CHECK(wait("") && d.choices().size() == 3 && d.choose(0));
    CHECK(d.line() && d.colour() == 6);
    CHECK(wait("On the beach.") && d.colour() == 9);
    // "interrupt": b, not yet heard, is put by and the talk goes on to
    // part b, its one thread played at once.
    CHECK(wait("Something else."));
    CHECK(state.talks[talkKey("christine", "ca", 0, 1)].status == 2);
    // Part b run dry, part a takes b back, with the goodbye it kept.
    CHECK(wait("") && d.choices().size() == 2);
    if (d.choices().size() == 2)
        CHECK(d.choices()[0].text == "And the bottle?" && d.choices()[1].text == "Good day.");
    CHECK(state.talks[talkKey("christine", "ca", 0, 1)].status == 0);
    // A line whose Event column walks someone can't be clicked past while
    // the walk is under way (0x43ed10).
    CHECK(d.choose(0) && wait("And the bottle?"));
    for (int i = 0; i < 10; i++)
        d.update(0.05f);
    CHECK(d.line() && d.line()->text == "And the bottle?" && !d.lineSkippable() && !d.choose(-1));
}

void testFinale() {
    // Act 8's solving talks end with gen_sumexit's first goodbye (0x43c26e).
    std::string rows = dialogueRow("8hpdr_christine\ta\ta\ta\tpoirot\t0\tYou took the bottle.") +
                       dialogueRow("8hpdr_christine\ta\ta\tb\tchristine\t0\tI did not.") +
                       dialogueRow("8hpdr_christine\ta\tb\ta\tpoirot\t0\tAnd the watch.") +
                       dialogueRow("gen_sumexit\t0\t3\ta\tpoirot\t0\tThat is all.");
    for (int r = 0; r < 5; r++)
        rows += dialogueRow("gen_christine_exit\t" + std::to_string(r) + "\t3\ta\tpoirot\t0\tGood day.");
    GameState state;
    state.act = "07";
    testing::FakeHost scripts;
    QuietHost host;
    DialogueManager d(state, scripts, host);
    d.setGame(euts::game());
    d.book().add(parseTable(dialogueTable(rows)));
    ScriptRunner runner(state, scripts);
    for (const char *act : {"07", "08"}) {
        state.act = act;
        // The goodbye act 7's talk made is kept (0x43bdbd): taken off, so
        // act 8 makes its own.
        d.book().parts().front().threads.erase(std::remove_if(d.book().parts().front().threads.begin(),
                                                              d.book().parts().front().threads.end(),
                                                              [](const auto &t) { return t.code == 0x62; }),
                                               d.book().parts().front().threads.end());
        CHECK(d.talk(runner, "8hpdr_christine", 0, -1, -1, true, -1, false, true));
        for (float t = 0; t < 0.5f; t += 0.05f)
            d.update(0.05f);
        CHECK(d.choosing() && d.choices().size() == 3 && d.boxHeight() == 160);
        if (d.choices().size() == 3)
            CHECK(d.choices()[2].text == (state.act == "08" ? "That is all." : "Good day."));
        d.drop();
    }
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

void testVisits() {
    // A visit to the act's variant counts for the scene's name; Orient
    // Express takes the name whole.
    GameState state;
    state.game = &euts::game();
    state.act = "05";
    state.scene = "ext.tennis_court01_05.ac3";
    state.texts["ext.tennis_court01.ac3"] = "01";
    state.texts["ext.tennis_court01_05.ac3"] = "05";
    CHECK(testCondition("beenthere ext.tennis_court01", state) &&
          testCondition("beenthere ext.tennis_court01 01", state));
    CHECK(testCondition("beenhere this", state) && !testCondition("beenthere this 01", state));
    CHECK(!testCondition("beenthere ext.tennis_court02", state));
    // The act as the story holds it ("01a"), against a visit the game
    // wrote by number alone ("01", a save of the original's).
    state.act = "01a";
    state.texts = {{"poirot.flat_01.ac3", "01"}};
    CHECK(visitAct(state) == "01" && testCondition("beenthere poirot.flat_01", state));
    state.game = nullptr;
    state.act = "05";
    state.texts = {{"salon_01_06a.ac2", "05"}};
    CHECK(!testCondition("beenthere salon_01", state) && testCondition("beenthere salon_01_06a", state));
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

// acts.txt's acts by number, the first of 01A to 01C; each over once its
// Completion Conditions all hold, the hint count gone as fewer are left.
void testActs() {
    const Table t = parseTable("Act\tPreLoad\tLocation to Load\tPost Load\tTime of Day\tWeather\tMusic\t"
                               "Completion Condition\tCompletion Condition Cont.\tCompletion Condition Cont.\n"
                               "01A\tfade out\tpoirot.flat\t\"scene poirot.flat_01\"\tday\t0\t0\t"
                               "\"tag a, tag b\"\ttag c\t0\n"
                               "01B\tfade out\tpoirot.flat\t\"scene poirot.flat_kristest\"\tday\t0\t0\t0\t0\t0\n"
                               "2\tfade out\thotel.lobby\t0\tnight\t0\tbeach\t0\t0\t0\n");
    const std::vector<ActRow> acts = readActs(t, &euts::game().flow);
    CHECK(acts.size() == 2 && acts[0].act == "01a" && acts[1].act == "02a");
    if (acts.size() != 2)
        return;
    CHECK(acts[0].postLoad == "scene poirot.flat_01" && acts[0].completion2 == "tag c");
    CHECK(acts[1].time == 1 && acts[1].music == "beach" && acts[1].location == "hotel.lobby");

    GameState state;
    state.game = &euts::game();
    testing::FakeHost host;
    ScriptRunner main(state, host);
    Story story(state, main);
    story.setActs(acts);
    state.eventsLeft = [&] { return story.conditionsLeft(); };
    CHECK(story.startAct("1", false) && state.act == "01a" && story.conditionsLeft() == 3);
    bool holds = false;
    CHECK(euts::condition(state, {"eventsleft", "3"}, holds) && holds);
    main.run("tag acthintcount 2, tag a");
    for (int i = 0; i < 3; i++)
        main.update(0.01f);
    CHECK(story.conditionsLeft() == 2 && !state.tags.count("acthintcount"));
    // The developers' list of them: each clause and whether it holds.
    const auto clauses = story.conditions();
    CHECK(clauses.size() == 3 && clauses[0].second && clauses[1].first == "tag b" && !clauses[1].second &&
          !clauses[2].second);
    host.started.clear();
    main.run("tag b, tag c");
    for (int i = 0; i < 4; i++)
        main.update(0.01f);
    CHECK(std::find(host.started.begin(), host.started.end(), "act 02") != host.started.end());
    // Act 2 has none: never over.
    CHECK(story.startAct("02", false) && story.conditionsLeft() == -1);
}

// A movie's subtitles are coloured as a conversation's: Epilogue's
// Poirot and Hastings as the players, where Orient Express would have
// taken them for two others.
void testSpeakerColours() {
    const char *const speakers[] = {"poirot", "hastings", "hastings", "christine", "poirot", "patrick"};
    SpeakerColours euts;
    std::vector<int> got;
    for (const char *s : speakers)
        got.push_back(euts.next(euts::game().talk, s));
    CHECK((got == std::vector<int>{6, 8, 8, 9, 6, 10}));
    SpeakerColours oe;
    got.clear();
    for (const char *s : speakers)
        got.push_back(oe.next(DialogueRules{}, s));
    CHECK((got == std::vector<int>{9, 10, 10, 9, 10, 9}));
}

// The stopwatch: a remark where nothing's timed, the timing once, then
// only the line; the ruins' tunnel once the ruins are timed.
void testStopwatch() {
    GameState state;
    CHECK(euts::stopwatch(state, "").empty());
    CHECK(euts::stopwatch(state, "Ext.Tennis_Court01.ac3") == std::string("talk gen_poirotadd 8"));
    CHECK(euts::stopwatch(state, "Int.Hotel_Lobby01.ac3") == std::string("talk gen_poirotadd 8"));
    state.tags["tennis_timing"] = 1;
    CHECK(euts::stopwatch(state, "Ext.Tennis_Court01.ac3") ==
          std::string("fade out, tag total_timing +1, tag tennis_timing +1, savescene this, scene "
                      "ext.islandsummit_ladderdeck 3 0, fade in, talk gen_timing 5, fade out, gotoscene, fade in"));
    state.tags["total_timing"] = 7;
    CHECK(euts::stopwatch(state, "Ext.Tennis_Court01.ac3").ends_with(", talk gen_timing 10"));
    state.tags["tennis_timing"] = 2;
    CHECK(euts::stopwatch(state, "Ext.Tennis_Court01.ac3") == std::string("talk gen_timing 5"));
    state.tags["ruins_timing"] = 2;
    CHECK(euts::stopwatch(state, "Ext.Monastery_Interior.ac3") == std::string("talk gen_timing 7"));
    state.tags["ruinstunnel_timing"] = 2;
    CHECK(euts::stopwatch(state, "Ext.Monastery_Interior.ac3") == std::string("talk gen_timing 8"));
    state.tags["pubtunnel_timing"] = 1;
    CHECK(euts::stopwatch(state, "Ext.Tunnels_SmugglersEnd01.ac3").find("scene ext.tunnels_cutterscave01 3 0") !=
          std::string::npos);
}

// "notevalid" asks the notebook; without one, nothing is left.
void testNoteValid() {
    GameState state;
    state.game = &euts::game();
    CHECK(!testCondition("notevalid", state));
    bool left = true;
    state.notesLeft = [&] { return left; };
    CHECK(testCondition("notevalid", state));
    left = false;
    CHECK(testCondition("!notevalid", state));
}

// "fosvalid" asks the Finger of Suspicion's table; without one, no hint.
void testFosValid() {
    GameState state;
    state.game = &euts::game();
    CHECK(!testCondition("fosvalid", state));
    bool hint = true;
    state.fingerHints = [&] { return hint; };
    CHECK(testCondition("fosvalid", state));
    hint = false;
    CHECK(testCondition("!fosvalid", state));
}

} // namespace

static const reluva::test::Suite
    kSuite("awe.unit.euts", {
                                {"dialogue tables", [](const std::filesystem::path &) { testDialogueTables(); }},
                                {"dialogue manager", [](const std::filesystem::path &) { testDialogueManager(); }},
                                {"finale", [](const std::filesystem::path &) { testFinale(); }},
                                {"acts", [](const std::filesystem::path &) { testActs(); }},
                                {"speaker colours", [](const std::filesystem::path &) { testSpeakerColours(); }},
                                {"talk condition", [](const std::filesystem::path &) { testTalkCondition(); }},
                                {"act condition", [](const std::filesystem::path &) { testActCondition(); }},
                                {"visits", [](const std::filesystem::path &) { testVisits(); }},
                                {"night lights", [](const std::filesystem::path &) { testNightLights(); }},
                                {"saves", [](const std::filesystem::path &) { testSaves(); }},
                                {"shuffle", [](const std::filesystem::path &) { testShuffle(); }},
                                {"stopwatch", [](const std::filesystem::path &) { testStopwatch(); }},
                                {"notevalid", [](const std::filesystem::path &) { testNoteValid(); }},
                                {"fosvalid", [](const std::filesystem::path &) { testFosValid(); }},
                            });
