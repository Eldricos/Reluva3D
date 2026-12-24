// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// And Then There Were None: its files as the game names and reads them,
// its scenes, and recognising the game, on files made here.

#include "engines/awe/attwn/acts.h"
#include "engines/awe/attwn/attwn.h"
#include "engines/awe/attwn/files.h"
#include "engines/awe/attwn/inventory.h"
#include "engines/awe/attwn/journal.h"
#include "engines/awe/attwn/script.h"
#include "engines/awe/formats/tables.h"
#include "engines/awe/formats/ac2.h"
#include "engines/awe/formats/savegame.h"
#include "engines/awe/games.h"
#include "engines/awe/game/conditions.h"
#include "engines/awe/game/dialogue.h"
#include "engines/awe/game/script.h"
#include "engines/awe/game/story.h"
#include "engines/awe/render/lighting.h"
#include "engines/registry.h"
#include "tests/engines/awe/fixtures.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::awe;

namespace {

// Lines as ac.exe writes them to an .act file: a count, then each line's
// length and its bytes XORed with 0x30.
std::vector<uint8_t> scramble(const std::vector<std::string> &lines) {
    std::vector<uint8_t> out = {uint8_t(lines.size()), uint8_t(lines.size() >> 8)};
    for (const std::string &l : lines) {
        out.push_back(uint8_t(l.size()));
        out.push_back(uint8_t(l.size() >> 8));
        for (char c : l)
            out.push_back(uint8_t(c) ^ 0x30);
    }
    return out;
}

std::vector<uint8_t> bytes(const std::string &s) {
    return {s.begin(), s.end()};
}

void putFile(const std::filesystem::path &p, const std::vector<uint8_t> &data) {
    std::filesystem::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
}

void testUnscramble() {
    std::vector<uint8_t> text;
    // An event file as the install has them ("wait .7"), its line endings kept.
    CHECK(!attwn::unscrambleText(scramble({"wait .7\n", "talk brent a\n"}), text));
    CHECK(text == bytes("wait .7\ntalk brent a\n"));
    // No lines, and a byte 0x30 itself (a 0 once unscrambled).
    CHECK(!attwn::unscrambleText({0, 0}, text) && text.empty());
    CHECK(!attwn::unscrambleText({1, 0, 1, 0, 0x30}, text) && text == std::vector<uint8_t>{0});
    // Cut short: a line missing, a line's bytes missing, no count.
    std::vector<uint8_t> act = scramble({"one\n", "two\n"});
    CHECK(attwn::unscrambleText(std::vector<uint8_t>(act.begin(), act.end() - 6), text));
    CHECK(attwn::unscrambleText(std::vector<uint8_t>(act.begin(), act.end() - 1), text));
    CHECK(attwn::unscrambleText({2}, text));
}

void testNames() {
    // The extension's first two letters made "ac" (0x403bd0), for the kinds
    // the game opens so; any case.
    CHECK(attwn::acName("Text/itemlist.txt") == "Text/itemlist.act");
    CHECK(attwn::acName("interface/cursor.TGA") == "interface/cursor.aca");
    CHECK(attwn::acName("x.jpg") == "x.acg" && attwn::acName("sound/vo/a.wav") == "sound/vo/a.acv");
    CHECK(attwn::acName("movie.bik").empty() && attwn::acName("scene.ac1").empty() && attwn::acName("txt").empty());
    CHECK(attwn::plainName("Text/Chapter01.act") == "Text/Chapter01.txt");
    CHECK(attwn::plainName("a.ACA") == "a.tga" && attwn::plainName("a.acg") == "a.jpg");
    CHECK(attwn::plainName("a.acv") == "a.wav" && attwn::plainName("scene.ac1").empty());
}

void testGameFiles(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "attwn";
    putFile(dir / "Text" / "itemlist.act", scramble({"Item\tItem Name\r\n", "Z0Record\trecord\r\n"}));
    putFile(dir / "Interface" / "cursor.aca", bytes("TGA"));
    putFile(dir / "Sound" / "VO" / "line.acv", bytes("RIFF"));
    putFile(dir / "FMV" / "intro.bik", bytes("BIKi"));
    putFile(dir / "Text" / "plain.txt", bytes("plain\n"));
    attwn::GameFiles files;
    CHECK(!files.open(dir));
    // Listed by their ordinary names; other kinds as they are.
    std::vector<std::string> names = files.list();
    std::sort(names.begin(), names.end());
    CHECK((names == std::vector<std::string>{"FMV/intro.bik", "Interface/cursor.tga", "Sound/VO/line.wav",
                                             "Text/itemlist.txt", "Text/plain.txt"}));
    // Read by them: the text unscrambled, the rest as it is.
    std::vector<uint8_t> data;
    CHECK(files.has("text/ITEMLIST.txt") && !files.read("text/ITEMLIST.txt", data));
    CHECK(data == bytes("Item\tItem Name\r\nZ0Record\trecord\r\n"));
    CHECK(!files.read("interface/cursor.tga", data) && data == bytes("TGA"));
    CHECK(!files.read("Sound/VO/line.wav", data) && data == bytes("RIFF"));
    CHECK(!files.read("Text/plain.txt", data) && data == bytes("plain\n"));
    // By its own name, an .act is as the install has it.
    CHECK(!files.read("Text/itemlist.act", data) && data.size() > 2 && data[2] == 16);
    CHECK(!files.has("text/missing.txt") && files.read("text/missing.txt", data));
    // A damaged .act says which file.
    putFile(dir / "Text" / "broken.act", {5, 0, 3});
    attwn::GameFiles again;
    CHECK(!again.open(dir));
    const Error err = again.read("Text/broken.txt", data);
    CHECK(err && err.message.find("broken.act") != std::string::npos);
}

// An .ac1 scene's bytes: tags as numbers, text a byte a character in
// fixed buffers.
struct Ac1 {
    std::vector<uint8_t> d;
    void u16(uint16_t v) { d.push_back(uint8_t(v)), d.push_back(uint8_t(v >> 8)); }
    void u32(uint32_t v) {
        for (int i = 0; i < 4; i++)
            d.push_back(uint8_t(v >> (8 * i)));
    }
    void f32(float f) {
        uint32_t v;
        std::memcpy(&v, &f, 4);
        u32(v);
    }
    void tag(const char *t) { u32(uint32_t(t[0]) << 24 | uint32_t(t[1]) << 16 | uint32_t(t[2]) << 8 | uint32_t(t[3])); }
    void text(const std::string &s, size_t chars) {
        for (size_t i = 0; i < chars; i++)
            d.push_back(i < s.size() ? uint8_t(s[i]) : 0xcd);
        d[d.size() - chars + std::min(s.size(), chars - 1)] = 0;
    }
};

void testScenes() {
    Ac1 b;
    b.tag("SCEN");
    b.text("Locations\\Kitchen\\Act01b\\kitchen01.ac1", 256);
    b.tag("BASE");
    b.text("Locations\\Kitchen\\Base\\kitchen01.ac1", 256);
    // A camera of 21 fields: its 18, the grid's size and its bytes, and
    // 1240 (ac.exe 0x4085e0), without Orient Express's whiteout.
    b.tag("CAMR");
    b.u16(21);
    for (int i = 0; i < 18; i++)
        i < 15 ? b.f32(float(i)) : b.u16(uint16_t(i));
    b.u16(2);
    for (uint8_t c : {0, 1, 2, 3})
        b.d.push_back(c);
    b.u32(7);
    // A picture, its name in Windows-1252 ("café"), and an OLDS: the
    // common fields' first two, then a SPRT of four.
    for (const char *t : {"2DOB", "OLDS"}) {
        b.tag(t);
        b.u16(2);
        b.text("Locations\\Kitchen\\Base\\Backgrounds\\kitchen01.jpg", 256);
        b.text("caf\xe9", 256);
        b.tag("SPRT");
        b.u16(4);
        b.u16(0);
        b.f32(1000);
        b.u16(1);
        b.u16(0);
    }
    b.tag("SHOW");
    b.u16(1);
    b.tag("DONE");
    Ac2Scene scene;
    CHECK(!parseAc1(b.d, scene) && scene.end == b.d.size());
    CHECK(scene.path == "Locations\\Kitchen\\Act01b\\kitchen01.ac1");
    CHECK(scene.records.size() == 7 && scene.records[1].tag == "BASE");
    CHECK(scene.records[1].text("scene") == "Locations\\Kitchen\\Base\\kitchen01.ac1");
    const Ac2Record *cam = scene.camera();
    CHECK(cam && cam->f("ambientG") == 1 && cam->field("grid") && cam->field("grid")->bytes.size() == 4);
    CHECK(cam && cam->i("1240") == 7 && !cam->field("whiteoutStart"));
    const std::vector<const Ac2Record *> objects = scene.objects();
    CHECK(objects.size() == 2 && objects[1]->tag == "OLDS" && objects[1]->text("name") == "caf\xc3\xa9");
    CHECK(objects.size() == 2 && objects[1]->part("SPRT") && objects[1]->part("SPRT")->f("scrollSpeed") == 1000);
    // Cut short: an error, not a read past the end.
    CHECK(parseAc1(std::vector<uint8_t>(b.d.begin(), b.d.begin() + 300), scene));
}

// Verify Game Files: the release's files, each scene through the .ac1
// reader and each .act unscrambled; a damaged one of each is named.
void testVerify(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("awe");
    if (!engine)
        return test::fail("awe isn't registered");
    const auto dir = tmp / "attwn";
    putFile(dir / "ac.exe", bytes("MZ"));
    putFile(dir / "granny2.dll", bytes("MZ"));
    putFile(dir / "Text" / "itemlist.act", scramble({"Item\tItem Name\r\n"}));
    Ac1 scene;
    scene.tag("SCEN");
    scene.text("Locations\\Kitchen\\Act01b\\kitchen01.ac1", 256);
    scene.tag("DONE");
    putFile(dir / "Locations" / "Kitchen" / "Act01b" / "kitchen01.ac1", scene.d);
    CHECK(!engine->verifyGameFiles("attwn", dir));

    putFile(dir / "Locations" / "Kitchen" / "Act01b" / "kitchen01.ac1",
            std::vector<uint8_t>(scene.d.begin(), scene.d.begin() + 100));
    putFile(dir / "Text" / "chapter01.act", {3, 0});
    const Error err = engine->verifyGameFiles("attwn", dir);
    CHECK(err && err.message.find("kitchen01.ac1") != std::string::npos &&
          err.message.find("chapter01.act") != std::string::npos);
    std::filesystem::remove(dir / "ac.exe");
    const Error missing = engine->verifyGameFiles("attwn", dir);
    CHECK(missing && missing.message.find("ac.exe") != std::string::npos);
}

void testScriptWords() {
    GameState state;
    state.game = &attwn::game();
    state.act = "02a";
    testing::FakeHost host;
    ScriptRunner r(state, host);
    // inc: the act's counter, when the act is one named (any case);
    // "needed" or else "possible".
    r.run("inc needed 01a 02A, inc needed 02a, inc possible 02a, inc possible 03a");
    for (int i = 0; i < 8 && !r.idle(); i++)
        r.update(0.1f);
    CHECK(state.tags["02a_neededcounter"] == 2 && state.tags["02a_possiblecounter"] == 1);
    CHECK(!state.tags.count("03a_possiblecounter") && host.started.empty());
    // suspicion: the tag suspicion_<who>, 0 if unset, against a number.
    state.tags["suspicion_wargrave"] = 2;
    CHECK(testCondition("suspicion wargrave 2", state) && !testCondition("suspicion wargrave 1", state));
    CHECK(testCondition("suspicion wargrave >1", state) && testCondition("suspicion Wargrave <3", state));
    CHECK(testCondition("suspicion blore 0", state) && testCondition("!suspicion blore >0", state));
    // The verb sets it, or moves it, kept to 0 or 1 (0x40d3df).
    r.run("suspicion blore 1, suspicion lombard +3, suspicion wargrave -1");
    for (int i = 0; i < 8 && !r.idle(); i++)
        r.update(0.1f);
    CHECK(state.tags["suspicion_blore"] == 1 && state.tags["suspicion_lombard"] == 1 &&
          state.tags["suspicion_wargrave"] == 1);
    // Orient Express has neither word: "suspicion" doesn't hold there, and
    // "inc" goes to the host as a verb it doesn't know.
    GameState other;
    other.tags["suspicion_wargrave"] = 2;
    CHECK(!testCondition("suspicion wargrave 2", other));
    other.act = "02a";
    ScriptRunner r2(other, host);
    r2.run("inc needed 02a");
    for (int i = 0; i < 8 && !r2.idle(); i++)
        r2.update(0.1f);
    CHECK(!other.tags.count("02a_neededcounter") && host.started.size() == 1 && host.started[0] == "inc needed 02a");
    // lastgame: whether the last save is there, as the scene page keeps it.
    CHECK(!testCondition("lastgame", state));
    state.values["lastgame"] = 1;
    CHECK(testCondition("lastgame", state) && !testCondition("!lastgame", state));
}

void testMachines() {
    GameState state;
    state.game = &attwn::game();
    std::string then;
    auto test = [&](const std::string &machine, const std::string &part = {}) {
        then.clear();
        CHECK(attwn::verb(state, {"test", machine, part}, then));
        return then;
    };
    // The apple press: what's missing said, the apples first; together,
    // juice, or cider from the basket's apples.
    CHECK(test("applepress") == "talk kitchen 5" && !testCondition("test applepress", state));
    for (const char *t : {"pressapples", "presscheesecloth", "pressglass"})
        state.tags[t] = 0;
    CHECK(test("applepress") == "talk kitchen 7");
    state.tags["presspropellor"] = 0;
    CHECK(testCondition("test applepress", state) && test("applepress").find("take juiceglass") != std::string::npos);
    addItem(state, "basketofapples", 4);
    CHECK(test("applepress").find("take ciderglass") != std::string::npos);
    // The projector: the last film is the end; the gramophone never "holds".
    state.tags["projector_bulb"] = 0;
    state.tags["projector_moviehello"] = 0;
    CHECK(test("projector").find("movie clip-hello, movie credits, reset, scene mainmenu01") != std::string::npos);
    state.tags["projector_moviehome"] = 0;
    CHECK(test("projector").find("talk narracottgen 137") != std::string::npos);
    CHECK(test("gramophone") == "talk narracottgen 2" && !testCondition("test gramophone", state));
    // The radio, by the part tried; what it runs goes in its place.
    state.tags["parlorradio_power"] = 0;
    CHECK(test("parlorradio", "power") == "updatemusic, talk parlor 7" && test("parlorradio", "tube") == "updatemusic");
    testing::FakeHost host;
    ScriptRunner r(state, host);
    r.run("test parlorradio tube, sound x");
    for (int i = 0; i < 8 && !r.idle(); i++)
        r.update(0.1f);
    CHECK((host.started == std::vector<std::string>{"updatemusic", "sound x"}));
    // One timer, the seconds since "timer" (0x40d9f2, 0x40a965).
    state.clock = 50;
    r.run("timer start");
    for (int i = 0; i < 8 && !r.idle(); i++)
        r.update(0.1f);
    CHECK(state.clock == 0 && testCondition("timer <30", state) && !testCondition("timer >30", state));
    state.clock = 31;
    CHECK(testCondition("timer >30", state) && state.timers.empty());
    // The coda, by who was saved.
    CHECK(attwn::movie(state, "coda") == "coda#1neitheralive" && attwn::movie(state, "credits") == "credits");
    state.tags["9a_lombardsaved"] = 0;
    CHECK(attwn::movie(state, "coda") == "coda#3lombardalive");
    state.tags["10a_verasaved"] = 0;
    CHECK(attwn::movie(state, "coda") == "coda#2bothalive");
}

void testDialogueTables() {
    // Its columns, as ac.exe's loader (0x431160) reads them: the 7th, Tone,
    // a note for the voice, dropped; Duration and Location unread.
    const std::string table =
        "Name\tAct\tConver.\tThread\tNest\tSpeaker\tTone\tLine\tLine Translation\tCondition\t"
        "Repeat\tPrevent\tEvent\tPovent\tDuration\tLocation\n"
        "marston\t01a\ta\ta\ta\tmarston\tsleeping noises\tNarracott!\t0\t0\t0\t0\t0\t0\t2,5\thall\n";
    DialogueBook book;
    book.tables = attwn::game().dialogue;
    book.add(parseTable(table));
    const std::vector<const DialogueLine *> lines = book.conversation("marston");
    CHECK(lines.size() == 1 && lines[0]->speaker == "marston" && lines[0]->text == "Narracott!");
    CHECK(lines.size() == 1 && lines[0]->target.empty() && lines[0]->duration == 0 && lines[0]->optional.empty());
    CHECK(book.tables.wrap == 750 && book.tables.events.size() == 3 &&
          std::string(book.tables.events[0]) == "dialogue/acts/events/");
    // Read as Orient Express's, the 7th would be a target to turn to.
    DialogueBook theirs;
    theirs.add(parseTable(table));
    CHECK(theirs.conversation("marston").size() == 1 && theirs.conversation("marston")[0]->target == "sleeping noises");
    CHECK(theirs.tables.wrap == 944);
}

// No voices, no events: each line lasts its length / 10 seconds, at least
// two (0x4333f7).
struct QuietHost : DialogueHost {
    bool playVoice(const std::string &) override { return false; }
    bool voicePlaying() override { return false; }
    void stopVoice() override {}
    std::string readText(const std::string &) override { return {}; }
    std::string sceneName() override { return "kitchen01"; }
    void talkStarting(const std::string &name) override { started.push_back(name); }
    std::vector<std::string> started;
};

void testDialogueManager() {
    const std::string head = "Name\tAct\tConver.\tThread\tNest\tSpeaker\tTone\tLine\tLine Translation\tCondition\t"
                             "Repeat\tPrevent\tEvent\tPovent\n";
    auto row = [](const std::string &cells) { return cells + "\t0\t0\t0\t0\t0\t0\n"; };
    std::string table =
        head + row("armstrong\t01a\ta\t1\ta\tarmstrong\t0\tInspector.") +
        row("armstrong\t01a\ta\ta\ta\tnarracott\t0\tYour name?") +
        row("armstrong\t01a\ta\ta\tb\tarmstrong\t0\tArmstrong.") + row("armstrong\t01a\ta\ta\tc\tblore\t0\tBlore.") +
        row("armstrong\t01a\ta\tb\ta\tnarracott\t0\tWhere were you?") +
        row("armstronggen\t0\ta\ta\ta\tnarracott\t0\tThe record?") +
        row("blore\t01a\ta\ta\ta\tnarracott\t0\tYour name?") + row("blore\t01a\ta\tb\ta\tnarracott\t0\tAnd you?") +
        row("armstronggenx\t0\ta\ta\ta\tnarracott\t0\tNot his.") +
        row("narracottgen\t0\t5\ta\ta\tnarracott\t0\tNothing more to say to her.") +
        row("narracottgen\t0\t6\ta\ta\tnarracott\t0\tNothing more to say to him.");
    for (int r = 0; r < 5; r++)
        table += row("armstrongexit\t0\t" + std::to_string(r) + "\t3\ta\tnarracott\t0\tGood day, Doctor.");
    GameState state;
    testing::FakeHost scripts;
    QuietHost host;
    DialogueManager d(state, scripts, host);
    d.setGame(attwn::game());
    d.book().add(parseTable(table));
    ScriptRunner runner(state, scripts);
    auto run = [&](float seconds) {
        for (float t = 0; t < seconds; t += 0.05f)
            d.update(0.05f);
    };
    // A click on him: the opening, then his own conversation's lines, the
    // one named exactly armstronggen (0x4324f4), and a goodbye: four rows,
    // so the box is 115 pixels, the second window (0x4328b6). It slides in
    // from the foot of the 800x600 frame. The inventory is left as it is.
    CHECK(d.talk(runner, "armstrong", 0, -1, -1, true, -1, false, true));
    CHECK(host.started.empty() && d.boxHeight() == 115 && d.window() == 1 && d.boxTop() == 600);
    run(0.5f);
    CHECK(d.boxTop() == 485 && d.line() && d.line()->text == "Inspector." && d.colour() == 9);
    run(2.5f);
    CHECK(d.choosing() && d.choices().size() == 4);
    if (d.choices().size() == 4)
        CHECK(d.choices()[0].text == "Your name?" && d.choices()[2].text == "The record?" &&
              d.choices()[3].text == "Good day, Doctor.");
    // Narracott's colour; then the others alternate, starting again after
    // each of his lines (0x433254).
    CHECK(d.choose(0) && d.line() && d.colour() == 8);
    run(2.5f);
    CHECK(d.line() && d.line()->text == "Armstrong." && d.colour() == 9);
    run(2.5f);
    CHECK(d.line() && d.line()->text == "Blore." && d.colour() == 10);
    run(2.5f);
    // Leaving: the goodbye, then the box slides away.
    CHECK(d.choosing() && d.choices().size() == 3 && d.choose(2));
    run(5.0f);
    CHECK(!d.active() && runner.idle());
    // Again, not by a click: no regreet, no visit tag; the opening, heard,
    // isn't played. The goodbye the click made stays in the conversation
    // (0x432c70), as the next click's replaces it. Two rows: 90 pixels.
    CHECK(d.talk(runner, "armstrong", 0, -1, -1, false, -1, false, true));
    CHECK(state.tags.empty());
    run(0.5f);
    CHECK(d.choosing() && d.choices().size() == 2 && d.boxHeight() == 90 && d.window() == 0);
    CHECK(d.choose(0));
    run(2.5f);
    // Only the goodbye left: it's said without asking.
    CHECK(!d.choosing() && d.line() && d.line()->text == "Good day, Doctor.");
    run(5.0f);
    CHECK(!d.active());
    // A choice left alone, not a goodbye, is offered, not played
    // (0x432ec1).
    CHECK(d.talk(runner, "blore", 0, -1, -1, false, -1, false, true));
    run(0.5f);
    CHECK(d.choosing() && d.choices().size() == 2 && d.choose(0));
    run(2.5f);
    CHECK(d.choosing() && d.choices().size() == 1 && d.choices()[0].text == "And you?");
    // The talk command: one option, no nogreet, no "+" (0x40d5f0).
    const TalkArgs t = parseTalkArgs({"armstrong", "a", "nogen", "3"}, true, attwn::game().talk);
    CHECK(!t.gen && t.number == -1 && t.greet && !t.plus);
    const TalkArgs plus = parseTalkArgs({"armstrong", "a+", "nogreet"}, true, attwn::game().talk);
    CHECK(!plus.plus && plus.greet && plus.number == 0 && plus.thread == '+' - 'A');
}

void testMissingNest() {
    // A nest missing from a thread is passed over, as Wargrave's line f in
    // 4A (0x431ee5); two missing in a row end it.
    std::string table = "Name\tAct\tConver.\tThread\tNest\tSpeaker\tTone\tLine\n";
    for (const char *line :
         {"wargrave\t04a\ta\ta\ta\twargrave\t0\tOne.", "wargrave\t04a\ta\ta\tb\twargrave\t0\tTwo.",
          "wargrave\t04a\ta\ta\td\twargrave\t0\tFour.", "wargrave\t04a\ta\tb\ta\twargrave\t0\tFirst.",
          "wargrave\t04a\ta\tb\td\twargrave\t0\tUnheard."})
        table += std::string(line) + "\t0\t0\t0\t0\t0\t0\n";
    GameState state;
    testing::FakeHost scripts;
    QuietHost host;
    DialogueManager d(state, scripts, host);
    d.setGame(attwn::game());
    d.book().add(parseTable(table));
    ScriptRunner runner(state, scripts);
    auto said = [&](int thread) {
        std::vector<std::string> lines;
        CHECK(d.talk(runner, "wargrave", 0, thread, -1, false, -1, false, true));
        for (int i = 0; i < 400 && d.active(); i++) {
            if (d.line() && (lines.empty() || lines.back() != d.line()->text))
                lines.push_back(d.line()->text);
            d.update(0.05f);
        }
        return lines;
    };
    CHECK((said(0) == std::vector<std::string>{"One.", "Two.", "Four."}));
    CHECK((said(1) == std::vector<std::string>{"First."}));
}

void testNothingToSay() {
    // A talk that finds nothing, whatever started it: Narracott's line,
    // "her" or "him" by the last character talked to (0x4325a0).
    std::string table = "Name\tAct\tConver.\tThread\tNest\tSpeaker\tTone\tLine\n";
    for (const char *line :
         {"armstrong\t01a\ta\ta\ta\tarmstrong\t0\tYes?", "claythorne\t01a\ta\ta\ta\tclaythorne\t0\tYes?",
          "narracottgen\t0\t5\ta\ta\tnarracott\t0\tTo her.", "narracottgen\t0\t6\ta\ta\tnarracott\t0\tTo him."})
        table += std::string(line) + "\t0\t0\t0\t0\t0\t0\n";
    GameState state;
    testing::FakeHost scripts;
    QuietHost host;
    DialogueManager d(state, scripts, host);
    d.setGame(attwn::game());
    d.book().add(parseTable(table));
    ScriptRunner runner(state, scripts);
    CHECK(attwn::game().talk.noTalkAlways);
    // No one talked to yet: the list's "contains" finds the empty name.
    CHECK(d.noTalk(runner) && d.line() && d.line()->text == "To her.");
    for (int i = 0; i < 200 && d.active(); i++)
        d.update(0.05f);
    CHECK(d.talk(runner, "armstrong", 0, -1, -1, false, -1, false, true));
    for (int i = 0; i < 200 && d.active(); i++)
        d.update(0.05f);
    CHECK(d.noTalk(runner) && d.line() && d.line()->text == "To him.");
}

void testLighting() {
    // A base scene's two lights and an act's version's one, merged.
    auto num = [](float v) {
        Ac2Value x;
        x.type = Ac2Value::Type::kF32;
        std::memcpy(&x.raw, &v, 4);
        return x;
    };
    auto whole = [](uint32_t v) {
        Ac2Value x;
        x.type = Ac2Value::Type::kU16;
        x.raw = v;
        return x;
    };
    auto light = [&](float y) { return Ac2Record{"LITE", {{"type", whole(3)}, {"y", num(y)}, {"dirY", num(-1)}}, {}}; };
    Ac2Scene scene;
    scene.records.push_back(light(1));
    scene.records.push_back(light(2));
    scene.actFrom = scene.records.size();
    scene.records.push_back(light(3));
    GameState state;
    state.game = &attwn::game();
    state.values["time"] = 2;
    // Night indoors: the base's lights off, the act's own on (0x41d760).
    SceneLighting lit = sceneLighting(scene, state);
    CHECK(lit.lights.size() == 1 && lit.lights[0].position[1] == 3);
    // A light the scene leaves at its defaults: this game's constructor's
    // (0x41d5a0), white and barely attenuated.
    CHECK(lit.lights.size() == 1 && lit.lights[0].diffuse[0] == 1 && lit.lights[0].attenuation[0] == 0);
    // Orient Express's: every light off at night.
    state.game = nullptr;
    CHECK(sceneLighting(scene, state).lights.empty());
    // Outdoors, this game's lights all stay on at night.
    state.game = &attwn::game();
    scene.records.push_back({"OUTD", {{"value", whole(1)}}, {}});
    CHECK(sceneLighting(scene, state).lights.size() == 3);
    // Without a camera, the ambient is the constructor's 0.5 grey
    // (0x408510); by day.
    state.values["time"] = 0;
    lit = sceneLighting(scene, state);
    CHECK(lit.lights.size() == 3 && lit.ambient[0] == 127 / 255.0f);
    // A picture's night file, late at night only, and only if there is one
    // (0x4080f9).
    auto has = [](const std::string &f) { return f == "rooms\\room03_night.jpg"; };
    CHECK(nightPictureFile("rooms\\room03.jpg", state, has) == "rooms\\room03.jpg");
    state.values["time"] = 2;
    CHECK(nightPictureFile("rooms\\room03.jpg", state, has) == "rooms\\room03_night.jpg");
    CHECK(nightPictureFile("rooms\\door.tga", state, has) == "rooms\\door.tga");
    state.game = nullptr;
    CHECK(nightPictureFile("rooms\\room03.jpg", state, has) == "rooms\\room03.jpg");
    // Particles and OLDS: at night outdoors only, not FAKE's case
    // (0x425a28, 0x43017e).
    state.game = &attwn::game();
    Rgb tint{};
    CHECK(nightOutdoorTint(scene, state, tint) && tint[2] == 0.78125f);
    Ac2Scene fake;
    fake.records.push_back({"FAKE", {{"value", whole(1)}}, {}});
    CHECK(!nightOutdoorTint(fake, state, tint) && nightPictureTint(fake, state, tint));
    state.values["time"] = 0;
    CHECK(!nightOutdoorTint(scene, state, tint));
    // A light with its 25th field set changes the first of its index
    // (0x42c9a4); none of the install's is.
    Ac2Scene lights;
    lights.records.push_back({"LITE", {{"index", whole(2)}, {"y", num(1)}}, {}});
    lights.records.push_back({"LITE", {{"index", whole(3)}, {"y", num(2)}}, {}});
    lights.records.push_back({"LITE", {{"index", whole(3)}, {"b6c", whole(1)}, {"y", num(9)}}, {}});
    replaceLights(lights);
    CHECK(lights.records.size() == 2 && lights.records[0].f("y") == 1 && lights.records[1].f("y") == 9);
}

void testSaves() {
    // Its layout (0x412e9f): text a byte a character, no GLBM, ACTI or TIMS.
    SaveGame save;
    save.description = "Café";
    save.time = "10:41";
    save.date = "11-14-26";
    save.timeOfDay = 2;
    save.location = "kitchen";
    save.scene = "Locations\\Act01b\\Kitchen01.ac1";
    save.actMajor = 1;
    save.actMinor = 2;
    save.tags = {{"01b_neededcounter", 3}};
    save.timers = {{"never written", 5}};
    // Thread "1" (0x60 here) and "c" with nest "0" (0x5f), as Orient
    // Express's loader codes them.
    save.talks = {{"marston", "01a", 0, 0x60, 1, -1}, {"wargrave", "06b", 0, 2, 2, 0x5f}};
    const SaveLayout &layout = attwn::game().saves.layout;
    const std::vector<uint8_t> bytes = writeSaveGame(save, layout);
    // DESC's four bytes, then its 32: "Caf", 0xe9 (Windows-1252), zeros.
    CHECK(bytes.size() > 40 && bytes[4] == 'C' && bytes[7] == 0xe9 && bytes[8] == 0 && bytes[36] == 'E');
    auto has = [&](const char *t) {
        const uint8_t want[4] = {uint8_t(t[3]), uint8_t(t[2]), uint8_t(t[1]), uint8_t(t[0])};
        return std::search(bytes.begin(), bytes.end(), want, want + 4) != bytes.end();
    };
    CHECK(has("GLBT") && has("TAGS") && has("TALK") && !has("GLBM") && !has("ACTI") && !has("TIMS"));
    // Written as this game's loader codes them (0x431696, 0x43177a): "1"
    // as 0x1a, "c" as 2, nest "0" as '0' - 'A'.
    const uint8_t talk[4] = {'K', 'L', 'A', 'T'};
    const size_t at = size_t(std::search(bytes.begin(), bytes.end(), talk, talk + 4) - bytes.begin());
    auto s32 = [&](size_t i) {
        return int32_t(bytes[i] | bytes[i + 1] << 8 | bytes[i + 2] << 16 | bytes[i + 3] << 24);
    };
    const size_t first = at + 4 + 2 + 32 + 32;
    const size_t second = first + 4 + 4 + 2 + 4 + 32 + 32;
    CHECK(at + 6 < bytes.size() && s32(first + 4) == 0x1a && s32(first + 10) == -1);
    CHECK(second + 14 <= bytes.size() && s32(second + 4) == 2 && s32(second + 10) == '0' - 'A');
    SaveGame back;
    CHECK(!readSaveGame(bytes, back, layout));
    CHECK(back.description == "Café" && back.scene == save.scene && back.actMinor == 2 && back.timeOfDay == 2);
    CHECK(back.tags.size() == 1 && back.tags[0].second == 3 && back.timers.empty());
    CHECK(back.talks.size() == 2 && back.talks[0].thread == 0x60 && back.talks[0].status == 1);
    CHECK(back.talks.size() == 2 && back.talks[1].thread == 2 && back.talks[1].nest == 0x5f &&
          back.talks[0].nest == -1);
    std::string description;
    std::string date;
    std::string time;
    CHECK(!readSaveHeader(bytes, description, date, time, layout) && description == "Café" && time == "10:41");
    CHECK(std::string(attwn::game().saves.extension) == ".ac1");
    // Read as Orient Express's, its text is wrong.
    CHECK(readSaveHeader(bytes, description, date, time) || description != "Café");
}

void testChapters(const std::filesystem::path &tmp) {
    // Text/Chapter01.txt on, as ac.exe reads them (0x402be0).
    const std::filesystem::path dir = tmp / "chapters";
    putFile(dir / "Text" / "Chapter01.act",
            scramble({"Act\tEvent\tTime of Day\tWeather\tCharacters in Act\tCompletion Conditions\tEvent\tMusic\tWhat "
                      "to do\r\n",
                      "1A\tscript chapter01start\t1\t1\tnarracott trogers\ttag 01a_neededcounter >0\t\"fade out, act "
                      "1b\"\twalkingaround01.mp3\t\r\n"}));
    putFile(dir / "Text" / "Chapter02.act",
            scramble({"Act\tEvent\tTime of Day\tWeather\tCharacters in Act\tCompletion Conditions\tEvent\tMusic\r\n",
                      "2B\t\"scene parlor06 1\"\t0\t2\tnarracott\t0\t0\twalkingaround02.mp3\r\n"}));
    attwn::GameFiles files;
    CHECK(!files.open(dir));
    std::vector<ActRow> rows;
    CHECK(!attwn::readChapters(files, rows) && rows.size() == 2);
    if (rows.size() == 2) {
        CHECK(rows[0].act == "01a" && rows[0].preLoad == "script chapter01start" && rows[0].location.empty());
        CHECK(rows[0].time == 1 && rows[0].weather == 1 && rows[0].event == "fade out, act 1b");
        CHECK((rows[0].characters == std::vector<std::string>{"narracott", "trogers"}));
        CHECK(rows[0].completion == "tag 01a_neededcounter >0" && rows[0].music == "walkingaround01.mp3");
        CHECK(rows[1].act == "02b" && rows[1].preLoad == "scene parlor06 1" && rows[1].weather == 2);
    }
    // A scene's place: up to its first '_', less its two digits (0x403310).
    CHECK(attwn::placeOf("Kitchen01") == "kitchen" && attwn::placeOf("kitchen01_closeup02") == "kitchen");
    CHECK(attwn::placeOf("upstairsbalcony04") == "upstairsbalcony");
    // "act <act> 0" takes the row without its start script (0x40b644).
    GameState state;
    testing::FakeHost host;
    ScriptRunner main(state, host);
    Story story(state, main);
    story.setActs(rows);
    CHECK(story.startAct("1a", false) && story.row() && main.idle() && !story.loading());
    CHECK(story.startAct("2b") && !main.idle() && !story.loading());
}

void testJournal(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "journal";
    putFile(dir / "Text" / "Journal" / "docs.act",
            scramble({"Sub-Heading\tCondition\tEntry\r\n", "Roger's Letter\ttag read_letter\t\"     Rogers,\"\r\n",
                      "Roger's Letter\ttag read_letter\tHang on to the package.\r\n",
                      "The Poem\tact >01a\tTen little sailor boys.\r\n", "short\r\n"}));
    putFile(dir / "Text" / "Journal" / "general.act",
            scramble({"Sub-Heading\tCondition\tEntry\r\n", "Owen\t0\tUnder suspicious circumstances.\r\n"}));
    attwn::GameFiles files;
    CHECK(!files.open(dir));
    GameState state;
    state.act = "01a";
    std::vector<std::string> sounds;
    const image::Image none;
    OverlayHost host{state,
                     files,
                     [&](const std::string &) -> const image::Image & { return none; },
                     [&](const std::string &f) { sounds.push_back(f); },
                     [](const std::string &t) { return t; },
                     [](const std::string &) {}};
    attwn::Journal j(host);
    // Its tables: three columns, the quotes off, short lines skipped.
    CHECK(j.entries(2).size() == 3 && j.entries(0).size() == 1 && j.entries(2)[0].text == "     Rogers,");
    // "journal 2": the Docs tab's contents; nothing shows till its
    // condition holds; the book blinks while it's closed.
    CHECK(j.verb({"journal", "2"}) && j.tab() == 2 && j.headings().empty() && !j.open());
    state.tags["read_letter"] = 0;
    j.verb({"journal", "2"});
    CHECK((j.headings() == std::vector<std::string>{"Roger's Letter"}));
    state.act = "01b";
    j.retest();
    CHECK((j.headings() == std::vector<std::string>{"Roger's Letter", "The Poem"}));
    // Its book opens it: it slides from 754 to 420 at 500 pixels a second.
    CHECK(!j.click(100, 100) && j.click(760, 30) && !sounds.empty() &&
          sounds.back() == "sound\\interface\\openclose.wav");
    for (int i = 0; i < 30; i++)
        j.update(0.05f);
    CHECK(j.open() && j.x() == 420);
    // A tab: its contents; a sub-heading: its entries.
    CHECK(j.click(420 + 100, 370) && j.tab() == 0 && j.heading().empty());
    CHECK(j.click(420 + 250, 370) && j.tab() == 2);
    CHECK(j.click(420 + 130, 70) && j.heading() == "Roger's Letter");
    // The arrow back, on its first page: the contents again (0x41bbbf).
    CHECK(j.click(420 + 115 - 10, 340) && j.heading().empty());
    j.click(420 + 130, 70);
    // Clicks elsewhere on it are its; off it, the scene's.
    CHECK(j.click(600, 200) && !j.click(100, 200));
    j.click(420 + 10, 30);
    for (int i = 0; i < 30; i++)
        j.update(0.05f);
    CHECK(!j.open() && j.x() == 754);
}

void testCharacters() {
    // charlist.txt as the game reads it (0x41a420): a quote opened and not
    // closed is dropped, where a table's would run on into the next row;
    // short lines passed over, a run of tabs one.
    const Table t = attwn::readCharacters("Use this Item\tOn this character\tCondition\tEvent\n"
                                          "needles\tbrent\t\"tag sew_step1, !tag sew_step3\ttalk brentgen 2\n"
                                          "fishingline\tbrent\t\"tag sew_step2\"\t\"talk brentgen 7, timer start\"\n"
                                          "short\tbrent\t1\tx\n"
                                          "brandy\t\tnarracott\t1\ttalk narracottgen 171\n");
    CHECK(t.rows.size() == 3);
    if (t.rows.size() == 3) {
        CHECK(t.cell(0, 0) == "needles" && t.cell(0, 2) == "tag sew_step1, !tag sew_step3" &&
              t.cell(0, 3) == "talk brentgen 2");
        CHECK(t.cell(1, 0) == "fishingline" && t.cell(1, 2) == "tag sew_step2" &&
              t.cell(1, 3) == "talk brentgen 7, timer start");
        CHECK(t.cell(2, 1) == "narracott" && t.cell(2, 3) == "talk narracottgen 171");
    }
}

void testInventory(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "inventory";
    putFile(dir / "Text" / "itemlist.act",
            scramble({"Item\tItem Name\tWhere\tActs\t2 Handed\tNotes\tDescription\tExamine\r\n",
                      "Record\trecord\tx\t0\t0\t0\tA record\t0\r\n",
                      "Letter\trogersletter\tx\t0\t0\t0\tA letter\t\"docs 65\"\r\n",
                      "Shaker\tshaker\tx\t0\t0\t0\tA shaker\t0\r\n", "Frame\tframe\tx\t0\t0\t0\tA frame\t0\r\n"}));
    putFile(dir / "Text" / "uselist.act", scramble({"Parts\tResult\tCan Decombine\tCan Combine\tCondition\tEvent\r\n",
                                                    "\"shaker, frame\"\tfilledshaker\t0\t1\t1\t0\r\n"}));
    attwn::GameFiles files;
    CHECK(!files.open(dir));
    GameState state;
    std::vector<std::string> sounds;
    std::vector<std::string> ran;
    const image::Image none;
    OverlayHost host{state,
                     files,
                     [&](const std::string &) -> const image::Image & { return none; },
                     [&](const std::string &f) { sounds.push_back(f); },
                     [](const std::string &t) { return t; },
                     [&](const std::string &s) { ran.push_back(s); }};
    attwn::Inventory inv(host);
    for (const char *i : {"record", "shaker", "frame"})
        addItem(state, i, 2);
    // A new item blinks for 5 seconds, then it's in the bag.
    addItem(state, "rogersletter", 1, 13);
    inv.update(0.1f);
    CHECK(inv.page() == 1 && inv.pages() == 3);
    for (int i = 0; i < 60; i++)
        inv.update(0.1f);
    CHECK(state.fresh.empty() && state.findItem("rogersletter", {1}) == nullptr);
    // Its sack opens it: it slides from -341 to -8.
    CHECK(!inv.click(100, 100) && inv.click(-341 + 350, 20) && sounds.back() == "sound\\interface\\openclose.wav");
    for (int i = 0; i < 30; i++)
        inv.update(0.05f);
    CHECK(inv.open() && inv.x() == -8);
    // The arrows turn the pages, round from the end.
    CHECK(inv.click(50, 35) && inv.page() == 0 && inv.click(50, 35) && inv.page() == 2);
    inv.click(290, 35);
    CHECK(inv.page() == 0);
    // Picked up, and put down in the tray.
    const int left = -8 + 34 + 5;
    CHECK(inv.slotAt(left, 52) == 0 && inv.slotAt(left + 71, 52 + 71) == 5 && inv.slotAt(left, 265) == 144 &&
          inv.slotAt(left + 61, 52) == -1);
    CHECK(inv.click(left, 52) && state.held == "record" && sounds.back() == "sound\\interface\\click4.wav");
    CHECK(inv.click(left, 265) && state.held.empty() && (inv.tray() == std::vector<std::string>{"record"}));
    // Nothing to read on it; then it goes back to the page.
    inv.examineButton();
    CHECK(ran.back() == "talk narracottgen 38");
    inv.click(left, 265);
    inv.click(left, 52);
    // Two that go together; then one that comes of them but not apart.
    inv.click(left + 71, 52);
    inv.click(left, 265);
    inv.click(left + 142, 52);
    inv.combineButton();
    CHECK(ran.back() == "sound interface\\combine, talk narracottgen 4" &&
          (inv.tray() == std::vector<std::string>{"filledshaker"}) && state.findItem("shaker", {4}));
    inv.combineButton();
    CHECK(ran.back() == "talk narracottgen 39");
    // A document: read into the journal, and used up by its Docs tab.
    inv.click(left, 265);
    inv.click(left + 71, 52);
    inv.click(290, 35);
    inv.click(left + 71, 52);
    inv.examineButton();
    CHECK(ran.back() == "sounda interface\\notebook, wait .5, talk narracottgen 65, journal 2" &&
          state.tags.count("read_rogersletter"));
    inv.closeExamine(2, true);
    CHECK(state.findItem("rogersletter", {4}) && inv.tray().empty());
}

void testRecord(const std::filesystem::path &tmp) {
    // Its close-up turns the record over: side B comes back, in its place.
    const std::filesystem::path dir = tmp / "record";
    putFile(dir / "Inventory" / "record" / "exmrecord.bik", bytes("not a movie"));
    putFile(dir / "Inventory" / "shaker" / "exmshaker.bik", bytes("not a movie"));
    attwn::GameFiles files;
    CHECK(!files.open(dir));
    GameState state;
    const image::Image none;
    OverlayHost host{state,
                     files,
                     [&](const std::string &) -> const image::Image & { return none; },
                     [](const std::string &) {},
                     [](const std::string &t) { return t; },
                     [](const std::string &) {}};
    attwn::Inventory inv(host);
    addItem(state, "shaker", 2);
    addItem(state, "record", 2);
    CHECK(inv.toTray({"shaker"}));
    inv.examine();
    inv.closeExamine(0, true);
    CHECK((inv.tray() == std::vector<std::string>{"shaker"}) && !state.findItem("recordb"));
    CHECK(inv.toTray({"record"}));
    inv.examine();
    CHECK(inv.showing());
    inv.closeExamine(0, true);
    CHECK((inv.tray() == std::vector<std::string>{"recordb"}) && state.findItem("record", {4}));
}

void testDetection(const std::filesystem::path &tmp) {
    // Its files, whatever their contents: the fallback.
    const std::filesystem::path dir = tmp / "detect";
    putFile(dir / "ac.exe", bytes("MZ"));
    putFile(dir / "granny2.dll", bytes("MZ"));
    putFile(dir / "Text" / "itemlist.act", scramble({"Item\n"}));
    const std::vector<DetectedGame> found = awe::detectGames(dir);
    CHECK(found.size() == 1 && found[0].gameId == "attwn");
    CHECK(found.size() == 1 && found[0].description.find("unknown release") != std::string::npos);
    // Opened as the game opens its files.
    std::unique_ptr<Archive> files;
    const GameInfo *game = nullptr;
    CHECK(!openInstall(dir, files, &game) && game && std::string(game->id) == "attwn" && game->playable);
    CHECK(files && files->has("text/itemlist.txt"));
    // Orient Express's files are still Orient Express.
    const std::filesystem::path motoe = tmp / "motoe";
    putFile(motoe / "motoe.exe", bytes("MZ"));
    putFile(motoe / "granny2.dll", bytes("MZ"));
    putFile(motoe / "Text" / "itemlist.txt", bytes("Item\n"));
    const std::vector<DetectedGame> other = awe::detectGames(motoe);
    CHECK(other.size() == 1 && other[0].gameId == "motoe");
    CHECK(!openInstall(motoe, files, &game) && game && std::string(game->id) == "motoe" && game->playable);
    CHECK(findGame("attwn") && findGame("motoe") && !findGame("euts"));
}

} // namespace

static const reluva::test::Suite
    kSuite("awe.unit.attwn", {
                                 {"unscrambling", [](const std::filesystem::path &) { testUnscramble(); }},
                                 {"names", [](const std::filesystem::path &) { testNames(); }},
                                 {"its files", [](const std::filesystem::path &tmp) { testGameFiles(tmp); }},
                                 {"scenes (.ac1)", [](const std::filesystem::path &) { testScenes(); }},
                                 {"script words", [](const std::filesystem::path &) { testScriptWords(); }},
                                 {"machines", [](const std::filesystem::path &) { testMachines(); }},
                                 {"dialogue tables", [](const std::filesystem::path &) { testDialogueTables(); }},
                                 {"dialogue manager", [](const std::filesystem::path &) { testDialogueManager(); }},
                                 {"nothing to say", [](const std::filesystem::path &) { testNothingToSay(); }},
                                 {"missing nest", [](const std::filesystem::path &) { testMissingNest(); }},
                                 {"lighting", [](const std::filesystem::path &) { testLighting(); }},
                                 {"saves", [](const std::filesystem::path &) { testSaves(); }},
                                 {"chapters", [](const std::filesystem::path &tmp) { testChapters(tmp); }},
                                 {"journal", [](const std::filesystem::path &tmp) { testJournal(tmp); }},
                                 {"inventory", [](const std::filesystem::path &tmp) { testInventory(tmp); }},
                                 {"record", [](const std::filesystem::path &tmp) { testRecord(tmp); }},
                                 {"charlist", [](const std::filesystem::path &) { testCharacters(); }},
                                 {"detection", [](const std::filesystem::path &tmp) { testDetection(tmp); }},
                                 {"verify game files", [](const std::filesystem::path &tmp) { testVerify(tmp); }},
                             });
