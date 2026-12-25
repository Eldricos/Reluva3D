// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Odyssey's unit tests: the 2DA tables and the talk table, built here as
// docs/engines/odyssey/games/kotor/formats/2da.md and tlk.md lay them out.

#include "common/bytes.h"
#include "common/stream.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/formats/two_da.h"

#include "tests/support/test.h"

#include <bit>
#include <cstring>
#include <map>
#include <string>
#include <string_view>
#include <vector>

using namespace reluva;
using namespace reluva::odyssey;

namespace {

using Bytes = std::vector<uint8_t>;

void append(Bytes &out, std::string_view s) {
    out.insert(out.end(), s.begin(), s.end());
}

void append16(Bytes &out, uint16_t v) {
    uint8_t b[2];
    writeLE16(b, v);
    out.insert(out.end(), b, b + 2);
}

void append32(Bytes &out, uint32_t v) {
    uint8_t b[4];
    writeLE32(b, v);
    out.insert(out.end(), b, b + 4);
}

Bytes bytesOf(std::string_view s) {
    return Bytes(s.begin(), s.end());
}

// A binary table, each label ended by `sep`, each text stored once in the
// order the cells first use it, as the game's are.
Bytes binaryTable(const std::vector<std::string> &columns, const std::vector<std::string> &rows,
                  const std::vector<std::vector<std::string>> &cells, char sep = '\t') {
    Bytes out = bytesOf("2DA V2.b\n");
    for (const std::string &column : columns) {
        append(out, column);
        out.push_back(uint8_t(sep));
    }
    out.push_back(0);
    append32(out, uint32_t(rows.size()));
    for (const std::string &row : rows) {
        append(out, row);
        out.push_back(uint8_t(sep));
    }
    std::string strings;
    std::map<std::string, uint16_t> at;
    for (const std::vector<std::string> &row : cells)
        for (const std::string &cell : row) {
            if (!at.count(cell)) {
                at[cell] = uint16_t(strings.size());
                strings += cell;
                strings += '\0';
            }
            append16(out, at[cell]);
        }
    append16(out, uint16_t(strings.size()));
    append(out, strings);
    return out;
}

const std::vector<std::string> kColumns = {"label", "strref", "model"};
const std::vector<std::string> kRows = {"0", "1", "2"};
const std::vector<std::vector<std::string>> kCells = {
    {"Chicken", "2013", "c_chicken"},
    {"", "", ""},
    {"Battle Horror", "1996", "c_chicken"},
};

void checkSample(const TwoDA &t) {
    CHECK(t.columns() == kColumns);
    CHECK(t.rows() == 3);
    CHECK(t.rowLabel(2) == "2");
    for (size_t row = 0; row < kRows.size(); ++row)
        for (size_t column = 0; column < kColumns.size(); ++column)
            CHECK(t.cell(row, column) == kCells[row][column]);
    CHECK(t.cell(2, "Model") == "c_chicken");
    CHECK(t.columnIndex("STRREF") == 1);
    CHECK(t.columnIndex("appearance") == -1);
    CHECK(t.rowIndex("1") == 1);
    CHECK(t.cell(3, 0).empty());
    CHECK(t.cell(0, "appearance").empty());
}

void testBinary() {
    TwoDA t;
    const Error err = t.parse(binaryTable(kColumns, kRows, kCells));
    CHECK(!err);
    CHECK(t.binary());
    CHECK(!t.partedByNuls());
    checkSample(t);
    CHECK(t.stringsField() == t.stringsBytes());
    CHECK(t.stringsBytes() == 43); // each text once, the empty one too
    CHECK(t.defaultValue().empty());

    // The strings' size isn't read, and a cell is read to its NUL from
    // wherever its offset points, inside another's text or not.
    Bytes shared = binaryTable({"a", "b"}, {"0"}, {{"abc", "x"}});
    writeLE16(&shared[shared.size() - 6 - 2 - 2], 1);
    writeLE16(&shared[shared.size() - 6 - 2], 99);
    TwoDA s;
    CHECK(!s.parse(shared));
    CHECK(s.cell(0, 0) == "abc" && s.cell(0, 1) == "bc");
    CHECK(s.stringsField() == 99 && s.stringsBytes() == 6);

    TwoDA none;
    CHECK(!none.parse(binaryTable({"a", "b"}, {}, {})));
    CHECK(none.rows() == 0 && none.columns().size() == 2);
}

// The global archives' 13 tables with NULs after each label read as their tabbed copies.
void testPartedByNuls() {
    TwoDA t;
    CHECK(!t.parse(binaryTable(kColumns, kRows, kCells, '\0')));
    CHECK(t.partedByNuls());
    checkSample(t);
}

// Words for row labels, and rows found by them whatever their case.
void testRowLabels() {
    TwoDA t;
    CHECK(!t.parse(binaryTable({"value"}, {"Key0", "action200", "key0"}, {{"a"}, {"b"}, {"c"}})));
    CHECK(t.rowIndex("KEY0") == 0);
    CHECK(t.rowIndex("Action200") == 1);
    CHECK(t.cell(size_t(t.rowIndex("action200")), "VALUE") == "b");
    CHECK(t.rowIndex("key1") == -1);
}

// What the program's search for the text form's default line, and its
// count of the labels, make of a binary table.
void testBinaryLabels() {
    // A first column labelled DEFAULT gives the next label as the default,
    // and is read as a label too. The bytes to the first line end, wherever it
    // is, are taken off what's left to read the labels in, so a line end must
    // come early enough, as one in a cell's text does here.
    const std::string late = "a\n" + std::string(40, 'x');
    TwoDA d;
    CHECK(!d.parse(binaryTable({"Default", "strref"}, {"0"}, {{late, "b"}})));
    CHECK(d.columns() == std::vector<std::string>({"Default", "strref"}));
    CHECK(d.defaultValue() == "strref" && d.cell(1, 0) == "strref" && d.cell(0, 1) == "b");
    TwoDA colon;
    CHECK(!colon.parse(binaryTable({"default", ":", "x"}, {"0"}, {{late, "b", "c"}})));
    CHECK(colon.defaultValue() == "x");
    TwoDA nuls;
    CHECK(!nuls.parse(binaryTable({"DEFAULT", ":y"}, {"0"}, {{late, "b"}}, '\0')));
    CHECK(nuls.defaultValue() == "y" && nuls.columns().size() == 2);
    TwoDA none;
    const Error err = none.parse(binaryTable({"default", "strref"}, {"0"}, {{"a", "b"}}));
    CHECK(err && err.message.find("after its DEFAULT line the program finds no column labels") != std::string::npos);

    // Blanks before the first label stay in it, as line ends don't.
    TwoDA blank;
    Bytes data = binaryTable({" a", "b"}, {"0"}, {{"x", "y"}});
    data.insert(data.begin() + 9, {'\r', '\n', ' ', '\t', '\n'});
    CHECK(!blank.parse(data));
    CHECK(blank.columns() == std::vector<std::string>({" a", "b"}) && blank.cell(0, "b") == "y");

    // The byte after the labels counted is passed over whatever it is, so a
    // line end there, which ends the line they're counted on, reads as the
    // list's NUL.
    for (const uint8_t end : {uint8_t('\n'), uint8_t('\r')}) {
        TwoDA lineEnd;
        Bytes ended = binaryTable(kColumns, kRows, kCells);
        ended[9 + std::string_view("label\tstrref\tmodel\t").size()] = end;
        CHECK(!lineEnd.parse(ended));
        checkSample(lineEnd);
    }
}

// Each cell is held as its place in the table's text, which is held once,
// so what a table holds is in proportion to its bytes however many cells
// it asks for.
void testHeldOnce() {
    // 512 rows that hold only their labels, of 512 columns, take a long
    // default each: held once, not once a cell.
    std::string text = "2DA V2.0\nDEFAULT: " + std::string(100, 'd') + "\n";
    for (int i = 0; i < 512; ++i)
        text += "a ";
    for (int i = 0; i < 512; ++i)
        text += "\n" + std::to_string(i);
    const Bytes defaults = bytesOf(text);
    TwoDA t;
    CHECK(!t.parse(defaults));
    CHECK(t.rows() == 512 && t.columns().size() == 512);
    CHECK(t.cell(511, 511) == std::string(100, 'd'));
    CHECK(t.cell(0, 0).data() == t.defaultValue().data() && t.cell(511, 511).data() == t.defaultValue().data());
    // It holds its bytes once, and where each row's cells start.
    CHECK(t.cellBytes() < 4 * defaults.size());

    // A row's word, then a missing one past two NULs, then a word: the
    // missing one is the default too.
    TwoDA gap;
    CHECK(!gap.parse(bytesOf(std::string_view("2DA V2.0\nDEFAULT: d\nA B C\n0 x\0\0z\n", 33))));
    CHECK(gap.cell(0, 0) == "x" && gap.cell(0, 1) == "d" && gap.cell(0, 2) == "z");

    // A binary table's cells read 2,000 tails of one string of 10,000 bytes,
    // held once.
    Bytes tails = binaryTable({"a", "b"}, std::vector<std::string>(1000, "r"),
                              std::vector<std::vector<std::string>>(1000, {"x", "x"}));
    const size_t offsets = tails.size() - 2 - 2 - 2 * 2000;
    for (size_t i = 0; i < 2000; ++i)
        writeLE16(&tails[offsets + 2 * i], uint16_t(i));
    tails.resize(tails.size() - 2);
    tails.insert(tails.end(), 10000, 's');
    tails.push_back(0);
    TwoDA b;
    CHECK(!b.parse(tails));
    CHECK(b.cell(0, 0).size() == 10000 && b.cell(999, 1).size() == 10000 - 1999);
    CHECK(b.cell(0, 1).data() == b.cell(0, 0).data() + 1);
    // The strings once, and each cell's place, a few times the 2 bytes it
    // takes in the file.
    CHECK(b.cellBytes() < 8 * tails.size());

    // Strings longer than the 65,536 bytes an offset can name: the last
    // place it names still has its text to the NUL, wherever that is.
    Bytes far = binaryTable({"a", "b"}, {"0"}, {{"x", "x"}});
    writeLE16(&far[far.size() - 2 - 2 - 2], 65535);
    far.resize(far.size() - 2);
    far.insert(far.end(), 70000, 's');
    far.push_back(0);
    TwoDA f;
    CHECK(!f.parse(far));
    CHECK(f.cell(0, 0).size() == 70000 && f.cell(0, 1).size() == 70000 - 65535);
}

// The text form as BioWare's document and the program have it.
void testText() {
    TwoDA t;
    const char *text = "2DA V2.0\r\n"
                       "DEFAULT: none\r\n"
                       "\r\n"
                       "        LABEL   STRREF\tModel\r\n"
                       "0       Chicken 2013    c_chicken\r\n"
                       "1       ****    ****    ****\r\n"
                       "\r\n"
                       "2       \"Battle Horror\" 1996\r\n"
                       "Three   Bear    1999    c_bear  extra\n"
                       "4 \"\" \"open quote";
    CHECK(!t.parse(bytesOf(text)));
    CHECK(!t.binary());
    CHECK(t.defaultValue() == "none");
    CHECK(t.columns() == std::vector<std::string>({"label", "strref", "model"}));
    CHECK(t.rows() == 5);
    CHECK(t.cell(0, "label") == "Chicken");
    CHECK(t.cell(1, 0).empty());
    CHECK(t.cell(1, 2).empty());
    CHECK(t.cell(2, 0) == "Battle Horror");
    CHECK(t.cell(2, 2) == "none"); // a row cut short takes the default
    CHECK(t.rowLabel(3) == "three");
    CHECK(t.cell(3, 2) == "c_bear");
    CHECK(t.cell(4, 0).empty());
    CHECK(t.cell(4, 1) == "open quote");
    CHECK(t.cell(4, 2) == "none");
    CHECK(t.cell(5, 0) == "none");
    CHECK(t.cell(0, "appearance") == "none");

    TwoDA plain;
    CHECK(!plain.parse(bytesOf("2DA V2.0\n\nA B\n0 x\n")));
    CHECK(plain.defaultValue().empty());
    CHECK(plain.cell(0, "b").empty());
    TwoDA lower;
    CHECK(!lower.parse(bytesOf("2DA V2.0\ndefault: x\nA\n0\n")));
    CHECK(lower.defaultValue() == "x" && lower.cell(0, 0) == "x");
    TwoDA empty;
    CHECK(!empty.parse(bytesOf("2DA V2.0\n\nA B\n")));
    CHECK(empty.rows() == 0);
}

// The text form where the program's loader goes its own way.
void testTextQuirks() {
    // DEFAULT with the colon apart: the line is read again as the labels, and
    // as much as it holds is cut off the table's end.
    TwoDA apart;
    CHECK(!apart.parse(bytesOf("2DA V2.0\nDEFAULT x\nA B\n0 1 2\n1 3 4\n")));
    CHECK(apart.defaultValue() == "x");
    CHECK(apart.columns() == std::vector<std::string>({"default", "x"}));
    CHECK(apart.rows() == 2);
    CHECK(apart.rowLabel(0) == "a" && apart.cell(0, 0) == "B" && apart.cell(0, 1) == "x");
    CHECK(apart.rowLabel(1) == "0" && apart.cell(1, 0) == "1" && apart.cell(1, 1) == "x");

    // Words after DEFAULT:'s value start the labels, and cut as much again.
    TwoDA after;
    CHECK(!after.parse(bytesOf("2DA V2.0\nDEFAULT: x A B\n0 1 2\n")));
    CHECK(after.columns() == std::vector<std::string>({"a", "b"}));
    CHECK(after.rows() == 1 && after.cell(0, 0) == "x" && after.cell(0, 1) == "x");

    // A quote left open on the default's line takes the line's end; in a row
    // it runs on to the next quote, and the next row is the next line all the
    // same.
    TwoDA open;
    CHECK(!open.parse(bytesOf("2DA V2.0\nDEFAULT: \"a b\nA\n0\n")));
    CHECK(open.defaultValue() == "a b\n" && open.cell(0, 0) == "a b\n");
    TwoDA across;
    CHECK(!across.parse(bytesOf("2DA V2.0\n\nA B\n0 \"x\ny\" z\n1 p q\n")));
    CHECK(across.rows() == 3);
    CHECK(across.cell(0, 0) == "x\ny" && across.cell(0, 1) == "z");
    CHECK(across.rowLabel(1) == "y\"" && across.cell(1, 0) == "z" && across.cell(1, 1).empty());
    CHECK(across.rowLabel(2) == "1" && across.cell(2, 1) == "q");

    // A NUL ends a word, and the next starts after it.
    TwoDA nul;
    CHECK(!nul.parse(bytesOf(std::string_view("2DA V2.0\n\nA B\n0 x\0y\n", 21))));
    CHECK(nul.cell(0, 0) == "x" && nul.cell(0, 1) == "y");
}

// Each way a table fails to read, and why.
void testRejects() {
    auto fails = [](const Bytes &data, const char *why) {
        TwoDA t;
        const Error err = t.parse(data);
        if (!err || err.message.find(why) == std::string::npos) {
            test::fail("2DA accepted, or rejected for another reason than \"" + std::string(why) +
                       "\": " + err.message);
            return;
        }
        CHECK(t.columns().empty() && t.rows() == 0);
    };
    fails(bytesOf("2DA "), "no 2DA signature");
    fails(bytesOf("TLK V3.0"), "no 2DA signature");
    fails(bytesOf("2DA V3.0\n"), "version V3.0");

    const Bytes good = binaryTable(kColumns, kRows, kCells);
    fails(Bytes(good.begin(), good.begin() + 14), "column labels run past the end");
    // Labels the program would count otherwise than they're laid out.
    fails(bytesOf(std::string_view("2DA V2.b\na\t\tb\t\0", 15)), "count its column labels as 2, not 3");
    fails(bytesOf(std::string_view("2DA V2.b\na b\t\0", 14)), "count its column labels as 2, not 1");
    // A CR LF after the labels: the program passes over the CR, and takes
    // the LF into the row count.
    Bytes crlf = binaryTable({"a", "b"}, {"0"}, {{"x", "y"}});
    crlf[13] = '\r';
    crlf.insert(crlf.begin() + 14, '\n');
    fails(crlf, "266 rows of 2 columns run past the end");
    fails(binaryTable({"\"a", "b\""}, {"0"}, {{"x", "y"}}), "count its column labels as 1, not 2");
    fails(binaryTable({"DEFAULT:", "a"}, {"0"}, {{"x", "y"}}), "first column label is DEFAULT:");
    fails(bytesOf(std::string_view("2DA V2.b\n\0\0\0\0\0", 14)), "no column labels");
    fails(bytesOf(std::string_view("2DA V2.b\na\t\0\1\0", 14)), "before its row count");
    Bytes tooMany = binaryTable({"a"}, {"0"}, {{"x"}});
    writeLE32(&tooMany[12], 1000);
    fails(tooMany, "1000 rows of 1 columns run past the end");
    writeLE32(&tooMany[12], 0xffffffff);
    fails(tooMany, "4294967295 rows of 1 columns run past the end");
    fails(bytesOf(std::string_view("2DA V2.b\na\t\0\1\0\0\0abcde", 21)), "row labels run past the end");
    fails(bytesOf(std::string_view("2DA V2.b\na\t\0\1\0\0\0abc\t\0\0\0", 23)), "cells' offsets run past the end");
    Bytes pastEnd = binaryTable({"a"}, {"0"}, {{"x"}});
    writeLE16(&pastEnd[pastEnd.size() - 6], 2);
    fails(pastEnd, "row 0, column a: its text runs past the end");
    Bytes noNul = binaryTable({"a"}, {"0"}, {{"x"}});
    noNul.pop_back();
    fails(noNul, "row 0, column a: its text runs past the end");

    fails(bytesOf("2DA V2.0\n\n\n"), "no column labels");
    fails(bytesOf("2DA V2.0\nDEFAULT: x\n"), "no column labels");
    fails(bytesOf("2DA V2.0\n\nA \"B\nC\" D E\n0 1\n"), "quoted column label runs on past its line");
    // 4,097 columns on a line, and as many rows of one byte each.
    std::string many = "2DA V2.0\n\n";
    for (int i = 0; i <= 4096; ++i)
        many += "a ";
    for (int i = 0; i <= 4096; ++i)
        many += "\n0";
    fails(bytesOf(many), "come to more than 16777216 cells");
}

void testOpen(const std::filesystem::path &tmp) {
    const std::filesystem::path path = tmp / "appearance.2da";
    CHECK(writeFile(path, binaryTable(kColumns, kRows, kCells)));
    TwoDA t;
    CHECK(!t.open(path));
    checkSample(t);
    const Error err = t.open(tmp / "missing.2da");
    CHECK(err && err.message.find("missing.2da") != std::string::npos);
}

struct TestString {
    uint32_t flags = 0;
    std::string sound;
    std::string text;
    float soundLength = 0.0f;
    uint32_t volumeVariance = 0;
    uint32_t pitchVariance = 0;
};

// A talk table with its strings' texts one after another, as dialog.tlk's are.
Bytes talkTable(const std::vector<TestString> &strings, uint32_t language = 0) {
    Bytes out = bytesOf("TLK V3.0");
    append32(out, language);
    append32(out, uint32_t(strings.size()));
    append32(out, uint32_t(20 + 40 * strings.size()));
    uint32_t at = 0;
    for (const TestString &s : strings) {
        append32(out, s.flags);
        std::string sound = s.sound;
        sound.resize(16, '\0');
        append(out, sound);
        append32(out, s.volumeVariance);
        append32(out, s.pitchVariance);
        append32(out, at);
        append32(out, uint32_t(s.text.size()));
        append32(out, std::bit_cast<uint32_t>(s.soundLength));
        at += uint32_t(s.text.size());
    }
    for (const TestString &s : strings)
        append(out, s.text);
    return out;
}

// The variances differ, so that an entry read from the wrong offset shows.
const std::vector<TestString> kStrings = {
    {7, "n_sample_voice01", "Hello, <FullName>.\nWelcome.", 0.0f, 11, 21},
    {6, "sample_voice02", "", 0.0f, 12, 22},
    {0x8000, "", "", 0.0f, 13, 23},
    {5, "ignored", "Text with a length", 2.5f, 14, 24},
    {7, "sample_room01", "", 0.0f, 15, 25},
    {2, "sample_voice03", "Text not read", 1.5f, 16, 26},
    {6, "sample_voice04", "Nor this", 3.25f, 17, 27},
};

void testTalkTable() {
    TalkTable tlk;
    CHECK(!tlk.load(talkTable(kStrings, 3)));
    CHECK(tlk.size() == 7);
    CHECK(tlk.language() == 3);
    for (uint32_t i = 0; i < tlk.size(); ++i) {
        const TalkTable::Entry e = tlk.entry(i);
        CHECK(e.flags == kStrings[i].flags && e.sound == kStrings[i].sound && e.text == kStrings[i].text);
        CHECK(e.soundLength == kStrings[i].soundLength);
        CHECK(e.volumeVariance == kStrings[i].volumeVariance && e.pitchVariance == kStrings[i].pitchVariance);
    }

    const TalkTable::Entry first = tlk.entry(0);
    CHECK(first.flags == 7);
    CHECK(first.sound == "n_sample_voice01"); // all 16 characters, no NUL
    CHECK(first.text == "Hello, <FullName>.\nWelcome.");
    CHECK(first.soundLength == 0.0f);
    CHECK(tlk.entry(3).soundLength == 2.5f);
    CHECK(tlk.entry(3).text == "Text with a length");
    CHECK(tlk.entry(3).sound == "ignored");

    const TalkTable::String hello = tlk.fetch(0);
    CHECK(hello.found);
    CHECK(hello.text == first.text);
    CHECK(hello.sound == "n_sample_voice01");

    const TalkTable::String voice = tlk.fetch(1);
    CHECK(voice.found && voice.text.empty() && voice.sound == "sample_voice02");

    const TalkTable::String missing = tlk.fetch(2);
    CHECK(!missing.found && missing.text.empty() && missing.sound.empty());

    // Flag 4 alone gives the length; with no flag 2 the sound isn't read.
    const TalkTable::String timed = tlk.fetch(3);
    CHECK(timed.found && timed.text == "Text with a length" && timed.soundLength == 2.5f && timed.sound.empty());
    // With no flag 1 the text isn't read, and with no flag 4 the length.
    const TalkTable::String soundOnly = tlk.fetch(5);
    CHECK(soundOnly.found && soundOnly.sound == "sample_voice03" && soundOnly.text.empty() &&
          soundOnly.soundLength == 0.0f);
    const TalkTable::String noText = tlk.fetch(6);
    CHECK(noText.found && noText.sound == "sample_voice04" && noText.text.empty() && noText.soundLength == 3.25f);

    // The top 8 bits are dropped; past the end is empty and not found, "none" empty and found.
    CHECK(tlk.fetch(0x01000000).text == first.text);
    CHECK(tlk.fetch(0xff000003).text == "Text with a length");
    const TalkTable::String past = tlk.fetch(7);
    CHECK(!past.found && past.text.empty());
    CHECK(!tlk.fetch(0x00ffffff).found);
    const TalkTable::String none = tlk.fetch(kNoStrRef);
    CHECK(none.found && none.text.empty() && none.sound.empty());

    TalkTable empty;
    CHECK(!empty.load(talkTable({})));
    CHECK(empty.size() == 0 && !empty.fetch(0).found);
}

void testTalkTableRejects(const std::filesystem::path &tmp) {
    auto fails = [](const Bytes &data, const char *why) {
        TalkTable tlk;
        const Error err = tlk.load(data);
        if (!err || err.message.find(why) == std::string::npos) {
            test::fail("talk table accepted, or rejected for another reason than \"" + std::string(why) +
                       "\": " + err.message);
            return;
        }
        CHECK(tlk.size() == 0);
    };
    const Bytes good = talkTable(kStrings);
    fails(Bytes(good.begin(), good.begin() + 19), "no TLK signature");
    fails(bytesOf("2DA V2.b\n00000000000"), "no TLK signature");
    Bytes v2 = good;
    std::memcpy(&v2[4], "V2.0", 4);
    fails(v2, "version V2.0, not V3.0");
    fails(Bytes(good.begin(), good.begin() + 20 + 40 * 7 - 1), "7 entries run past the end");
    Bytes textAt = good;
    writeLE32(&textAt[16], uint32_t(good.size() + 1));
    fails(textAt, "its text starts past the end");
    writeLE32(&textAt[16], 0xffffffff);
    fails(textAt, "its text starts past the end");
    fails(Bytes(good.begin(), good.end() - 1), "string 6's text runs past the end");
    // Counts that would wrap round in 32 bits.
    Bytes huge = good;
    writeLE32(&huge[12], 0xffffffff);
    fails(huge, "4294967295 entries run past the end");
    Bytes wraps = good;
    writeLE32(&wraps[20 + 28], 0xfffffff0);
    writeLE32(&wraps[20 + 32], 0x20);
    fails(wraps, "string 0's text runs past the end");
    // An entry with no text is checked all the same.
    Bytes noText = good;
    writeLE32(&noText[20 + 40 * 2 + 28], uint32_t(good.size()));
    writeLE32(&noText[20 + 40 * 2 + 32], 1);
    fails(noText, "string 2's text runs past the end");

    const std::filesystem::path path = tmp / "dialog.tlk";
    CHECK(writeFile(path, good));
    TalkTable tlk;
    CHECK(!tlk.open(path));
    CHECK(tlk.size() == 7 && tlk.fetch(3).text == "Text with a length");
    const Error err = tlk.open(tmp / "dialogf.tlk");
    CHECK(err && err.message.find("dialogf.tlk") != std::string::npos && tlk.size() == 0);
}

} // namespace

static const reluva::test::Suite
    kSuite("odyssey.unit.tables",
           {
               {"binary 2da", [](const std::filesystem::path &) { testBinary(); }},
               {"2da parted by nuls", [](const std::filesystem::path &) { testPartedByNuls(); }},
               {"2da row labels", [](const std::filesystem::path &) { testRowLabels(); }},
               {"binary 2da labels", [](const std::filesystem::path &) { testBinaryLabels(); }},
               {"text 2da", [](const std::filesystem::path &) { testText(); }},
               {"text 2da quirks", [](const std::filesystem::path &) { testTextQuirks(); }},
               {"2da cells held once", [](const std::filesystem::path &) { testHeldOnce(); }},
               {"2da rejects", [](const std::filesystem::path &) { testRejects(); }},
               {"2da file", [](const std::filesystem::path &tmp) { testOpen(tmp); }},
               {"talk table", [](const std::filesystem::path &) { testTalkTable(); }},
               {"talk table rejects", [](const std::filesystem::path &tmp) { testTalkTableRejects(tmp); }},
           });
