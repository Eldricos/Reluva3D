// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The script page's text, apart from the editor: lines read and written
// back, the cursor over UTF-8, typing indented by the blocks, undo by
// words, pasting and indenting lines; each word's colour where it
// stands; what a word being typed could be; a tag under the mouse; and
// the script's warnings against the map, on their lines.

#include "engines/strata/editor/checks.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/editor/script_text.h"
#include "engines/strata/game/script.h"
#include "engines/strata/game/things.h"
#include "tests/support/test.h"

#include <algorithm>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::strata;
using edit::ScriptColour;
using edit::ScriptText;
using edit::TextPlace;

namespace {

void typeEach(ScriptText &t, const std::string &s) {
    for (const char c : s)
        t.type(std::string(1, c));
}

// Text set and written back, with and without a newline at its end, and with \r\n; none is empty.
void testLines(const std::filesystem::path &) {
    ScriptText t;
    t.set("on start\n  stop\nend\n");
    CHECK(t.lines() == std::vector<std::string>({"on start", "  stop", "end"}) && !t.dirty());
    CHECK(t.text() == "on start\n  stop\nend\n");
    t.set("a\r\nb");
    CHECK(t.lines() == std::vector<std::string>({"a", "b"}) && t.text() == "a\nb\n");
    t.set("");
    CHECK(t.lines() == std::vector<std::string>({""}) && t.text().empty());
}

// Typing a script as it's written, with Enter only: each line indented by the blocks it's in, an end or else put
// back a step as the line's left, the cursor where the next word goes; an empty line left empty.
void testIndenting(const std::filesystem::path &) {
    ScriptText t;
    for (const char *line :
         {"on trigger 5", "if pressed = 2", "sound secret", "else", "message \"No.\"", "end", "end"}) {
        t.type(line);
        t.newline();
    }
    CHECK(t.text() == "on trigger 5\n  if pressed = 2\n    sound secret\n  else\n    message \"No.\"\n  end\nend\n\n");
    CHECK(t.cursor() == TextPlace({7, 0}));
    CHECK(t.depth(2) == 2 && t.depth(3) == 1 && t.depth(6) == 0);
    // Enter in the middle of a line: the rest goes down, indented, the spaces either side dropped.
    t.set("on start\n  message \"a\"   stop\nend\n");
    t.place({1, 15});
    t.newline();
    CHECK(t.lines()[1] == "  message \"a\"" && t.lines()[2] == "  stop" && t.cursor() == TextPlace({2, 2}));
}

// A word typed a letter at a time is one step of undo; a space one of its own; undone back to as it was, it isn't
// changed. Redo brings each back, and an edit after an undo drops the redo.
void testUndo(const std::filesystem::path &) {
    ScriptText t;
    t.set("");
    typeEach(t, "set x");
    CHECK(t.text() == "set x\n" && t.dirty());
    CHECK(t.undo() && t.text() == "set \n");
    CHECK(t.undo() && t.text() == "set\n");
    CHECK(t.undo() && t.text().empty() && !t.dirty());
    CHECK(!t.undo());
    CHECK(t.redo() && t.redo() && t.text() == "set \n" && t.dirty());
    t.type("y");
    CHECK(!t.redo() && t.text() == "set y\n");
    t.saved();
    CHECK(!t.dirty());
    // Moving the cursor ends a run of typing.
    t.place({0, 0});
    t.type("a");
    t.place({0, 6});
    t.type("b");
    CHECK(t.text() == "aset yb\n" && t.undo() && t.text() == "aset y\n");
}

// The cursor over a character of two bytes, a selection over lines copied, cut and pasted back, a paste of lines
// keeping them, Home to the text then the line's start, and lines indented and put back a step.
void testEditing(const std::filesystem::path &) {
    ScriptText t;
    t.set("é x\nab");
    t.move(ScriptText::Move::kRight);
    CHECK(t.cursor() == TextPlace({0, 2}));
    t.backspace();
    CHECK(t.lines()[0] == " x" && t.cursor() == TextPlace({0, 0}));
    t.move(ScriptText::Move::kEnd);
    t.move(ScriptText::Move::kDown, true);
    CHECK(t.selection() == "\nab");
    t.backspace();
    CHECK(t.text() == " x\n");
    t.paste("on start\n  stop\nend");
    CHECK(t.text() == " xon start\n  stop\nend\n" && t.cursor() == TextPlace({2, 3}));
    CHECK(t.undo() && t.text() == " x\n");

    t.set("  stop");
    t.place({0, 5});
    t.move(ScriptText::Move::kHome);
    CHECK(t.cursor().col == 2);
    t.move(ScriptText::Move::kHome);
    CHECK(t.cursor().col == 0);

    t.set("a\nb\nc");
    t.place({0, 0});
    t.place({2, 1}, true);
    t.indent(false);
    CHECK(t.text() == "  a\n  b\n  c\n" && t.cursor() == TextPlace({2, 3}));
    t.indent(true);
    t.indent(true);
    CHECK(t.text() == "a\nb\nc\n");
    t.selectAll();
    CHECK(t.selection() == "a\nb\nc");
    // An end typed on its own line goes out a step at once.
    t.set("on start\n  stop\n  ");
    t.place({2, 2});
    t.type("end");
    CHECK(t.lines()[2] == "end" && t.cursor() == TextPlace({2, 3}));
    // A tab typed is spaces; a control character isn't typed.
    t.set("");
    t.type("\tx\x01");
    CHECK(t.text() == "  x\n");
}

// Each word's colour where it stands, as the compiler would read it there.
void testColours(const std::filesystem::path &) {
    ThingCatalog things;
    const auto colours = [&](const std::string &line) {
        std::vector<ScriptColour> out;
        for (const edit::ColourSpan &s : edit::colourLine(line, things))
            out.push_back(s.colour);
        return out;
    };
    using C = ScriptColour;
    CHECK(colours("on trigger 5 # the switch") ==
          std::vector<ScriptColour>({C::kKeyword, C::kEvent, C::kNumber, C::kComment}));
    CHECK(colours("  special door_open 3") == std::vector<ScriptColour>({C::kCommand, C::kName, C::kNumber}));
    CHECK(colours("  if count >= 2") ==
          std::vector<ScriptColour>({C::kKeyword, C::kVariable, C::kCompare, C::kNumber}));
    CHECK(colours("  if not done") == std::vector<ScriptColour>({C::kKeyword, C::kKeyword, C::kVariable}));
    CHECK(colours("  spawn grunt 2") == std::vector<ScriptColour>({C::kCommand, C::kName, C::kNumber}));
    CHECK(colours("  message \"Hi # there\"") == std::vector<ScriptColour>({C::kCommand, C::kText}));
    CHECK(colours("  sound nope") == std::vector<ScriptColour>({C::kCommand, C::kUnknown}));
    CHECK(colours("  frob 3") == std::vector<ScriptColour>({C::kUnknown, C::kNumber}));
    CHECK(colours("on sometime") == std::vector<ScriptColour>({C::kKeyword, C::kUnknown}));
    CHECK(colours("  message \"open") == std::vector<ScriptColour>({C::kCommand, C::kUnknown}));
    const std::vector<edit::ColourSpan> spans = edit::colourLine("  wait 1.5", things);
    CHECK(spans.size() == 2 && spans[0].from == 2 && spans[0].to == 6 && spans[1].from == 7 && spans[1].to == 10);
}

// What a word being typed could be: "on" outside a block, commands and if, else and end in one, events after on,
// actions, sounds and kinds of thing after their commands, the script's variables, comparisons, and the map's tags;
// nothing in a quote.
void testCompletion(const std::filesystem::path &) {
    ThingCatalog things;
    edit::ScriptFacts facts;
    facts.sectorTags = {1, 12, 30};
    facts.triggerTags = {5};
    const auto choices = [&](const std::string &text, TextPlace at) {
        ScriptText t;
        t.set(text);
        t.place(at);
        return edit::complete(t, things, facts).choices;
    };
    CHECK(choices("o", {0, 1}) == std::vector<std::string>({"on"}));
    CHECK(choices("on t", {0, 4}) == std::vector<std::string>({"trigger"}));
    CHECK(choices("on trigger ", {0, 11}) == std::vector<std::string>({"5"}));
    CHECK(choices("on start\n  sp\nend", {1, 4}) == std::vector<std::string>({"special", "spawn"}));
    CHECK(choices("on start\n  e\nend", {1, 3}) == std::vector<std::string>({"else", "end", "exit"}));
    CHECK(choices("on start\n  special door\nend", {1, 14}) ==
          std::vector<std::string>({"door", "door_open", "door_close"}));
    CHECK(choices("on start\n  special door 1\nend", {1, 16}) == std::vector<std::string>({"1", "12"}));
    CHECK(choices("on start\n  light 3\nend", {1, 9}) == std::vector<std::string>({"30"}));
    CHECK(choices("on start\n  sound secr\nend", {1, 12}) == std::vector<std::string>({"secret"}));
    CHECK(choices("on start\n  set count 1\n  add c\nend", {2, 7}) == std::vector<std::string>({"count"}));
    CHECK(choices("on start\n  if count >\nend", {1, 12}) == std::vector<std::string>({">", ">="}));
    CHECK(choices("on start\n  if n\nend", {1, 6}) == std::vector<std::string>({"not"}));
    CHECK(choices("on start\n  message \"o\nend", {1, 12}).empty());
    CHECK(choices("on start # o", {0, 12}).empty());
    const std::vector<std::string> gifts = choices("on start\n  give \nend", {1, 7});
    CHECK(!gifts.empty());
    for (const std::string &g : gifts)
        CHECK(things[things.find(g)].kind == ThingKind::kPickup);
    const std::vector<std::string> spawned = choices("on start\n  spawn \nend", {1, 8});
    CHECK(std::find(spawned.begin(), spawned.end(), "grunt") != spawned.end());
    CHECK(std::find(spawned.begin(), spawned.end(), "player1") == spawned.end());

    // Chosen, the word typed is replaced.
    ScriptText t;
    t.set("on start\n  sp\nend");
    t.place({1, 4});
    const edit::Completion c = edit::complete(t, things, facts);
    t.complete(c.from, c.choices[1]);
    CHECK(t.lines()[1] == "  spawn" && t.cursor() == TextPlace({1, 7}));
}

// A tag under the mouse, where a tag goes; a number that isn't one, none.
void testTagAt(const std::filesystem::path &) {
    CHECK(edit::tagAt("on trigger 5", 11) == 5);
    CHECK(edit::tagAt("on killed 40", 12) == 40);
    CHECK(edit::tagAt("  light 7 200", 8) == 7);
    CHECK(!edit::tagAt("  light 7 200", 11));
    CHECK(edit::tagAt("  special door 12", 16) == 12);
    CHECK(edit::tagAt("  spawn grunt 3", 14) == 3);
    CHECK(!edit::tagAt("  wait 5", 7) && !edit::tagAt("on every 5", 9) && !edit::tagAt("on trigger x", 11));
}

// The script's warnings against a map with nothing tagged, each on its line: the block's, and its steps'; and the
// map's facts for completion.
void testNotes(const std::filesystem::path &) {
    ThingCatalog things;
    Level level;
    edit::SectorStyle style;
    std::string error;
    const int s = edit::drawRectangle(level, {0, 0}, {128, 128}, style, error);
    level.sectors[size_t(s)].tag = 7;
    level.things.push_back({"grunt", {32, 32}, 0, thingflag::kAllSkills, 9});
    Script script;
    CHECK(!compileScript("on trigger 4\n  light 7 0\n  special door 8\nend\n", things, script));
    const std::vector<ScriptNote> notes = scriptNotes(level, things, script);
    CHECK(notes.size() == 2 && notes[0].line == 1 && notes[1].line == 3 && notes[1].handlerLine == 1);
    CHECK(notes[1].text == "works sectors tagged 8, but there are none.");
    const edit::ScriptFacts facts = edit::scriptFacts(level, things);
    CHECK(facts.sectorTags == std::vector<int>({7}) && facts.monsterTags == std::vector<int>({9}));
    CHECK(facts.triggerTags.empty() && facts.destinationTags.empty());
}

static const test::Suite kSuite("strata.unit.scripttext",
                                {
                                    {"lines", [](const std::filesystem::path &tmp) { testLines(tmp); }},
                                    {"indenting", [](const std::filesystem::path &tmp) { testIndenting(tmp); }},
                                    {"undo", [](const std::filesystem::path &tmp) { testUndo(tmp); }},
                                    {"editing", [](const std::filesystem::path &tmp) { testEditing(tmp); }},
                                    {"colours", [](const std::filesystem::path &tmp) { testColours(tmp); }},
                                    {"completion", [](const std::filesystem::path &tmp) { testCompletion(tmp); }},
                                    {"tag at", [](const std::filesystem::path &tmp) { testTagAt(tmp); }},
                                    {"notes", [](const std::filesystem::path &tmp) { testNotes(tmp); }},
                                });

} // namespace
