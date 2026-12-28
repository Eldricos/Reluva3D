// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo's unit tests: the script file's table of classes and
// entries, its references and its animations, a scene drawn and played
// from them, the board, the diary and the map, and the data viewer's
// pages showing it, on files built here.
//
//   reluva-tests scoobydoo.unit.scripts

#include "common/stream.h"
#include "engines/scoobydoo/formats/scenes.h"
#include "engines/scoobydoo/formats/scripts.h"
#include "engines/scoobydoo/game/game_data.h"
#include "engines/scoobydoo/game/places.h"
#include "engines/scoobydoo/game/scene_player.h"
#include "engines/scoobydoo/game/screens.h"
#include "engines/scoobydoo/pages/pages.h"
#include "engines/viewer_registry.h"

#include "tests/support/test.h"

#include <algorithm>
#include <set>

using namespace reluva;
using namespace reluva::scoobydoo;

namespace {

namespace stdfs = std::filesystem;

struct Writer {
    std::vector<uint8_t> out;

    void u16(uint32_t v) {
        out.push_back(uint8_t(v));
        out.push_back(uint8_t(v >> 8));
    }
    void u32(uint32_t v) {
        u16(v & 0xffff);
        u16(v >> 16);
    }
    void names(const std::vector<std::string> &names) {
        std::string pool;
        std::vector<uint32_t> offsets;
        for (const std::string &n : names) {
            offsets.push_back(uint32_t(pool.size()));
            pool += n;
            pool += '\0';
        }
        u16(uint32_t(names.size()));
        u32(uint32_t(pool.size()));
        for (uint32_t o : offsets)
            u32(o);
        out.insert(out.end(), pool.begin(), pool.end());
    }
};

struct Entry {
    std::string name;
    uint16_t cls = 0;
    uint32_t records = 0;
    std::vector<uint8_t> data;
};

// A scripts file laid out as `Mummy.mms` is; `poolCut` shortens the
// entries' name pool by that many bytes, to break it.
std::vector<uint8_t> makeScripts(const std::vector<std::pair<std::string, uint16_t>> &classes,
                                 const std::vector<Entry> &entries, size_t poolCut = 0) {
    Writer t; // the table, after the offsets
    t.u16(12);
    t.u16(0xffff);
    t.u16(0xffff);
    t.u32(1);
    t.u32(uint32_t(entries.size() - 1));
    t.u16(0);
    t.u16(uint32_t(classes.size()));
    std::vector<std::string> classNames;
    for (const auto &[name, size] : classes) {
        t.u16(size);
        classNames.push_back(name);
    }
    t.names(classNames);
    std::vector<std::string> entryNames;
    for (const Entry &e : entries) {
        t.u32(e.records);
        entryNames.push_back(e.name);
    }
    for (const Entry &e : entries)
        t.u16(e.cls);
    t.names(entryNames);
    t.out.erase(t.out.end() - std::ptrdiff_t(poolCut), t.out.end());

    Writer w;
    const std::string tag = "MMFW Scripts";
    w.out.assign(tag.begin(), tag.end());
    w.out.resize(16);
    w.out.push_back('I');
    w.out.push_back('I');
    w.u16(3);
    w.u32(0);
    w.u16(0);
    w.u32(0);
    w.u32(0);
    w.u16(uint32_t(entries.size()));
    uint32_t at = uint32_t(0x24 + (entries.size() + 1) * 4 + t.out.size());
    for (const Entry &e : entries) {
        w.u32(at);
        at += uint32_t(e.data.size());
    }
    w.u32(at);
    w.out.insert(w.out.end(), t.out.begin(), t.out.end());
    for (const Entry &e : entries)
        w.out.insert(w.out.end(), e.data.begin(), e.data.end());
    return w.out;
}

// An application naming entry 2 (as minus 2), an animation longer than
// its records, and a rule of two 4-byte records.
const std::vector<std::pair<std::string, uint16_t>> kClasses = {{"MummyApplication", 4}, {"LogicStatement", 4}};
const std::vector<Entry> kEntries = {
    {"theMummyApplication", 0, 1, {0xfe, 0xff, 0xff, 0xff}},
    {"Daphne_A", 0, 1, {1, 2, 3, 4, 5, 6}},
    {"theDigSiteOnClickOnCharcoal", 1, 2, {0, 0, 0, 0, 3, 0, 7, 0}},
};

void testTable(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", makeScripts(kClasses, kEntries)));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    CHECK(file.classes().size() == 2);
    CHECK(file.classes()[1].name == "LogicStatement" && file.classes()[1].recordSize == 4);
    CHECK(file.entries().size() == 3);
    CHECK(file.entries()[2].name == "theDigSiteOnClickOnCharcoal" && file.entries()[2].records == 2);
    CHECK(file.classOf(2).name == "LogicStatement");
    CHECK(file.find("THEDIGSITEONCLICKONCHARCOAL") == 2 && file.find("none") == -1);
    CHECK(file.wholeRecords(0) && !file.wholeRecords(1) && file.wholeRecords(2));
    std::vector<uint8_t> data;
    CHECK(!file.read(2, data) && data == kEntries[2].data);
}

// Minus an entry's number names it; -1, 0 and numbers past the last don't.
void testReferences(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", makeScripts(kClasses, kEntries)));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    CHECK(file.reference(0xfffffffe) == 2);
    CHECK(file.reference(0xffffffff) == -1);
    CHECK(file.reference(0) == -1);
    CHECK(file.reference(0xfffffffd) == -1);
    CHECK(file.reference(7) == -1);
    CHECK(file.reference16(0xfffe) == 2 && file.reference16(0xffff) == -1 && file.reference16(2) == -1);
    // In a field known to be a reference, -1 is entry 1.
    CHECK(file.entryNamed(0xffffffff) == 1 && file.entryNamed(0xfffffffe) == 2 && file.entryNamed(0) == -1);
}

void testBroken(const stdfs::path &tmp) {
    ScriptFile file;
    CHECK(writeFile(tmp / "short.mms", makeScripts(kClasses, kEntries, 3)));
    CHECK(file.open(tmp / "short.mms"));

    std::vector<Entry> noClass = kEntries;
    noClass[2].cls = 5;
    CHECK(writeFile(tmp / "class.mms", makeScripts(kClasses, noClass)));
    CHECK(file.open(tmp / "class.mms"));

    std::vector<Entry> tooMany = kEntries;
    tooMany[2].records = 3;
    CHECK(writeFile(tmp / "records.mms", makeScripts(kClasses, tooMany)));
    CHECK(file.open(tmp / "records.mms"));
}

// An animation's records, five numbers each, then its name.
Entry animation(const std::string &name, const std::vector<std::vector<uint16_t>> &records) {
    Writer w;
    for (const std::vector<uint16_t> &r : records)
        for (size_t f = 0; f < 5; f++)
            w.u16(f < r.size() ? r[f] : 0);
    w.out.insert(w.out.end(), name.begin(), name.end());
    w.out.push_back(0);
    return {name, 0, uint32_t(records.size()), w.out};
}

// Two layers: a picture from the hard disk's file at a point, a sound,
// then the second layer emptied on the last frame.
const std::vector<std::vector<uint16_t>> kTent = {
    {0},
    {1, 2},
    {2, 2},
    {3},
    {5, 1, 100},
    {6, 0, 1, 393, 164},
    {7, 67, 10000},
    {8, 1, 1},
    {9, 1165, 0},
    {5, 32767, 65535},
    {6, 0, 1, 400, 170},
    {6, 1, 65535},
    {11, 6},
};

void testAnimation(const stdfs::path &tmp) {
    const std::vector<Entry> entries = {animation("DSclickTent", kTent),
                                        {"theMoviesScene", 1, 1, {1, 0, 0, 0, 'A', 0, 'B', 'C', 0}}};
    CHECK(writeFile(tmp / "Mummy.mms", makeScripts({{"Animation", 10}, {"SceneSplashScreen", 4}}, entries)));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    CHECK(!file.wholeRecords(0) && !file.wholeRecords(1));
    std::vector<uint8_t> extra;
    CHECK(!file.readExtra(1, extra) && extra == std::vector<uint8_t>({'A', 0, 'B', 'C', 0}));

    ScriptAnimation anim;
    CHECK(!file.readAnimation(0, anim));
    CHECK(anim.name == "DSclickTent" && anim.layers == 2 && anim.field2 == 2);
    CHECK(anim.frames.size() == 2);
    const AnimationFrame &first = anim.frames[0];
    CHECK(first.mark == 1 && first.duration == 100 && first.layers.size() == 1);
    CHECK(first.layers[0].shown && first.layers[0].x == 393 && first.layers[0].y == 164);
    CHECK(first.layers[0].newPicture && first.layers[0].picture.index == 67 && first.layers[0].picture.file == 10000);
    CHECK(first.events.size() == 2 && first.events[1].kind == 9 && first.events[1].value == 1165);
    const AnimationFrame &last = anim.frames[1];
    CHECK(last.mark == kAnimationEnd && last.duration == kAnimationHold && last.layers.size() == 2);
    CHECK(!last.layers[0].newPicture && !last.layers[1].shown);
    CHECK(last.events.size() == 1 && last.events[0].kind == 11 && last.events[0].value == 6);
    CHECK(file.readAnimation(1, anim)); // not an animation
}

void testBrokenAnimation(const stdfs::path &tmp) {
    auto fails = [&tmp](const std::vector<std::vector<uint16_t>> &records) {
        CHECK(writeFile(tmp / "anim.mms", makeScripts({{"Animation", 10}}, {animation("a", records)})));
        ScriptFile file;
        ScriptAnimation anim;
        return !file.open(tmp / "anim.mms") && file.readAnimation(0, anim);
    };
    std::vector<std::vector<uint16_t>> r = kTent;
    r[6] = {7, 1, 0, 0, 0};
    r.insert(r.begin() + 7, {7, 2, 0}); // a second picture for one layer
    CHECK(fails(r));
    r = kTent;
    r[5] = {6, 2, 3}; // a layer past the count
    CHECK(fails(r));
    r = kTent;
    r[9] = {5, 0, 100}; // no end
    CHECK(fails(r));
    r = kTent;
    r.insert(r.begin() + 4, {6, 0, 1}); // before the first frame
    CHECK(fails(r));
    r = kTent;
    r[7] = {4}; // a kind not known
    CHECK(fails(r));
}

// Records of 16- and 32-bit fields, as `{16, v}` and `{32, v}`.
std::vector<uint8_t> fields(const std::vector<std::pair<int, uint32_t>> &values) {
    Writer w;
    for (const auto &[bits, v] : values) {
        if (bits == 16)
            w.u16(v);
        else
            w.u32(v);
    }
    return w.out;
}

uint32_t ref(uint32_t entry) {
    return uint32_t(-int32_t(entry));
}

// The dig site, cut down: a GenericScene naming its common scene, whose
// background is picture 42, with Daphne standing (her animation is entry
// 1, named as -1), the tent to click, and the charcoal. As `person` 1,
// she is Scooby to the game, and her standing part loops through his
// ready cue. With `object`, the tent is an animating object too, 9, and
// the scene has sequences by number: its first arrival is the tent's
// sequence and its fright the film's, which never plays at the first
// level and always at the second. From place 27 it comes in with the
// tent's or the film's; to 27 it goes out with the objects' the first
// time, as flag 15 says, and with the tent's later; to 5,
// with the film's; its exit to 27 is a box along the bottom, and it has
// three lines for an item that does nothing. Its logic statements: a click on object 9 picks up the
// charcoal, and going to 27 with item 2 plays the film; with flag 3 set,
// the objects' sequence runs on entering. With `object`, its music is
// 1142. The film's sequence stops the music, plays the film, sets flag 3,
// gives the next clue and plays the music again, as the frights do.
// With `pairs`, objects and the sequences a click on them may play (kind 18).
std::vector<uint8_t> digSite(uint16_t person = 3, bool object = false, const std::string &scene = "theDigSiteScene",
                             const std::vector<std::pair<uint32_t, uint32_t>> &pairs = {}) {
    std::vector<std::pair<std::string, uint16_t>> classes = {{"GenericScene", 4},
                                                             {"Animation", 10},
                                                             {"CommonInteractionScene", 10},
                                                             {"AvatarInstance", 14},
                                                             {"Avatar", 10},
                                                             {"Clickable", 12},
                                                             {"PictureObject", 22},
                                                             {"Sequence", 10},
                                                             {"LipsPicture", 6},
                                                             {"CharacterWithSound", 8},
                                                             {"AnimationObject", 14},
                                                             {"SequenceSet", 8},
                                                             {"CommonApplicationData", 20},
                                                             {"ExitSequenceSet", 8},
                                                             {"SceneAndGameState", 8},
                                                             {"LogicStatementPool", 4},
                                                             {"LogicStatement", 10},
                                                             {"ExitMolecule", 22},
                                                             {"RawPicture", 4},
                                                             {"Cursor", 20},
                                                             {"CursorSet", 4},
                                                             {"Sound", 4},
                                                             {"ToolbarScene", 10},
                                                             {"ToolbarData", 20},
                                                             {"InventorySlots", 28},
                                                             {"AnimationInstance", 10},
                                                             {"RawPictureList", 10},
                                                             {"PictureWithoutLayer", 8},
                                                             {"InventoryData", 8},
                                                             {"Dialog", 8}};
    std::vector<std::vector<uint16_t>> daphne = {{0},
                                                 {1, 2},
                                                 {2, 1},
                                                 {3},
                                                 {5, 1, 83},
                                                 {6, 0, 1, 129, 90},
                                                 {7, 325, 10000},
                                                 {5, 2, 83},
                                                 {6, 0, 1, 0, 0},
                                                 {7, 229, 10000},
                                                 {6, 1, 65535},
                                                 {5, 0, 65535},
                                                 {5, 6, 65535},
                                                 {6, 0, 1, 0, 0},
                                                 {7, 229, 10000},
                                                 {6, 1, 2, 17, 0},
                                                 {7, 142, 10000},
                                                 {5, 32767, 83},
                                                 {6, 0, 65535}};
    if (person == 1) {
        daphne[11] = {5, 0, 83};
        daphne.insert(daphne.begin() + 12, {{10, 1}, {11, 2}});
    }
    std::vector<Entry> entries = {
        {scene, 0, 1, fields({{32, ref(2)}})},
        animation("Daphne_A", daphne),
        {"theDigSiteCommonInfo", 2, uint16_t(object ? 18 : 5),
         fields({{16, 0}, {16, 42}, {16, 0},       {32, 0}, {16, 3},  {32, ref(3)},  {32, 0}, {16, 8},  {32, ref(5)},
                 {32, 0}, {16, 10}, {32, ref(7)},  {32, 0}, {16, 16}, {32, ref(13)}, {32, 0}, {16, 11}, {32, ref(15)},
                 {32, 0}, {16, 23}, {32, ref(17)}, {32, 0}, {16, 6},  {32, 1},       {32, 0}, {16, 7},  {32, 2},
                 {32, 0}, {16, 4},  {32, ref(19)}, {32, 0}, {16, 5},  {32, ref(20)}, {32, 0}, {16, 22}, {32, ref(21)},
                 {32, 0}, {16, 19}, {32, ref(22)}, {32, 0}, {16, 20}, {32, ref(23)}, {32, 0}, {16, 2},  {32, ref(27)},
                 {32, 0}, {16, 12}, {32, ref(28)}, {32, 0}, {16, 9},  {32, ref(34)}, {32, 0}, {16, 1},  {16, 1142},
                 {16, 0}, {32, 0}})},
        {"theDigSiteAvatarInstances", 3, 1, fields({{32, ref(4)}, {16, 423}, {16, 200}, {16, 301}, {32, 0}})},
        // Her mouth moves every 80 ms, in layer 1.
        // Her help line is 464.
        {"daphneAAvatar", 4, 8,
         fields({{16, 0},  {32, person}, {32, 0},       {16, 1}, {32, 0xffffffff}, {32, 0},       {16, 4},
                 {32, 80}, {32, 0},      {16, 3},       {32, 1}, {32, 0},          {16, 6},       {32, ref(9)},
                 {32, 0},  {16, 6},      {32, ref(10)}, {32, 0}, {16, 6},          {32, ref(11)}, {32, 0},
                 {16, 7},  {16, 464},    {16, 10000},   {32, 0}})},
        {"theDigSiteClickables", 5, 1, fields({{16, 1}, {16, 0}, {16, 201}, {16, 3}, {32, ref(6)}})},
        animation("DSclickTent", kTent),
        {"theDigSitePictureObjects", 6, 1,
         fields({{32, 7}, {16, 1504}, {16, 10000}, {16, 201}, {16, 581}, {16, 335}, {32, 0xffffffff}, {32, 159}})},
        // Picking up the charcoal: Daphne plays her standing part and
        // speaks, the charcoal goes, and item 2 and flag 3 are set.
        {"theDigSiteSequencePickUpCharcoal", 7, 9,
         fields({{16, 2},      {32, person}, {32, 0},  {16, 3},   {32, 2},  {32, 0}, {16, 0},
                 {32, person}, {32, 0},      {16, 1},  {16, 330}, {16, 0},  {32, 0}, {16, 33},
                 {32, 0},      {32, 0},      {16, 14}, {32, 7},   {32, 0},  {16, 7}, {32, 2},
                 {32, 0},      {16, 31},     {32, 3},  {32, 0},   {16, 32}, {32, 1}, {32, 0}})},
        // Her mouths: shut below 1, then two more open.
        {"daphneALips0", 8, 1, fields({{16, 480}, {16, 10000}, {16, 0x0101}})},
        {"daphneALips1", 8, 1, fields({{16, 481}, {16, 10000}, {16, 0x0606}})},
        {"daphneALips2", 8, 1, fields({{16, 482}, {16, 10000}, {16, 0x0a0a}})},
        // Film 5 in file 1000, then flag 3 is set.
        {"theDigSiteSequenceFilm", 7, 6,
         fields({{16, 16},
                 {32, 0},
                 {32, 0},
                 {16, 4},
                 {16, 5},
                 {16, 1000},
                 {32, 0},
                 {16, 31},
                 {32, 3},
                 {32, 0},
                 {16, 32},
                 {32, 1},
                 {32, 0},
                 {16, 11},
                 {32, 0},
                 {32, 0},
                 {16, 15},
                 {32, 0},
                 {32, 0}})},
        // Her one idle line: line 331.
        {"theDigSiteTimeoutStatements", 9, 1, fields({{16, person}, {16, 0}, {16, 331}, {16, 0}})},
        // The tent over the whole screen, then flag 3 is set.
        {"theDigSiteSequenceTent", 7, 3,
         fields({{16, 5}, {32, ref(6)}, {32, 0}, {16, 31}, {32, 3}, {32, 0}, {16, 32}, {32, 1}, {32, 0}})},
        {"theDigSiteAnimatingObjects", 10, 1, fields({{32, 9}, {16, 250}, {32, ref(6)}, {32, 100}, {16, 0}})},
        // Object 9 hidden, shown and played from its part 1; the idle
        // sequences emptied, then 5 added.
        {"theDigSiteSequenceObjects", 7, 6,
         fields({{16, 14},
                 {32, 9},
                 {32, 0},
                 {16, 13},
                 {32, 9},
                 {32, 0},
                 {16, 6},
                 {32, 9},
                 {32, 0},
                 {16, 3},
                 {32, 1},
                 {32, 0},
                 {16, 19},
                 {32, 0},
                 {32, 0},
                 {16, 17},
                 {32, 5},
                 {32, 0}})},
    };
    if (object) {
        entries.push_back(
            {"theDigSiteSequenceSet", 11, 4,
             fields({{32, 1}, {32, ref(14)}, {32, 2}, {32, ref(12)}, {32, 3}, {32, ref(16)}, {32, 4}, {32, ref(8)}})});
        entries.push_back(
            {"theCommonApplicationData", 12, 1, fields({{32, ref(33)}, {32, 0}, {32, 100}, {32, 100}, {32, 961}})});
        entries.push_back({"theDigSiteEntranceSequences", 13, 2, fields({{32, 27}, {32, 1}, {32, 27}, {32, 2}})});
        entries.push_back(
            {"theDigSiteExitSequences", 13, 3, fields({{32, 27}, {32, 3}, {32, 27}, {32, 1}, {32, 5}, {32, 2}})});
        entries.push_back({"theDigSiteFirstExits", 14, 1, fields({{32, 27}, {32, 15}})});
        entries.push_back({"theDigSiteLogicSequences", 15, 2, fields({{32, ref(24)}, {32, ref(25)}})});
        entries.push_back({"theDigSiteStartupSequences", 15, 1, fields({{32, ref(26)}})});
        entries.push_back({"theDigSiteOnClickOnTent", 16, 3,
                           fields({{16, 0}, {32, 0}, {32, 0}, {16, 3}, {32, 9}, {32, 0}, {16, 14}, {32, 4}, {32, 0}})});
        entries.push_back({"theDigSiteExitWithCharcoal", 16, 4,
                           fields({{16, 0},
                                   {32, 0},
                                   {32, 0},
                                   {16, 4},
                                   {32, 27},
                                   {32, 0},
                                   {16, 6},
                                   {32, 2},
                                   {32, 0},
                                   {16, 14},
                                   {32, 2},
                                   {32, 0}})});
        entries.push_back({"theDigSiteSetupObjects", 16, 4,
                           fields({{16, 8},
                                   {32, 0},
                                   {32, 0},
                                   {16, 10},
                                   {32, 3},
                                   {32, 0},
                                   {16, 12},
                                   {32, 1},
                                   {32, 0},
                                   {16, 14},
                                   {32, 3},
                                   {32, 0}})});
        // The way to 27 along the bottom, at depth 100.
        entries.push_back({"theDigSiteExits", 17, 1,
                           fields({{32, 27},
                                   {16, 180},
                                   {16, 363},
                                   {16, 640},
                                   {16, 480},
                                   {16, 100},
                                   {16, 405},
                                   {16, 10000},
                                   {32, 153}})});
        // What's said for an item that does nothing: two of Daphne's lines,
        // and one by person 9, who isn't here.
        entries.push_back({"theGangInvalidInventoryResponse", 9, 3,
                           fields({{16, 3},
                                   {16, 0},
                                   {16, 600},
                                   {16, 0},
                                   {16, 9},
                                   {16, 0},
                                   {16, 601},
                                   {16, 0},
                                   {16, 3},
                                   {16, 0},
                                   {16, 602},
                                   {16, 0}})});
        // The exit's cursor: two pictures, 80 milliseconds each.
        entries.push_back({"downPictures", 18, 2, fields({{16, 1465}, {16, 10000}, {16, 1466}, {16, 10000}})});
        entries.push_back({"downCursor", 19, 1,
                           fields({{32, 153}, {16, 11}, {16, 37}, {32, 80}, {32, ref(29)}, {16, 504}, {16, 10000}})});
        entries.push_back({"theGameCursors", 20, 2, fields({{32, ref(30)}, {32, ref(32)}})});
        // A cursor below 151 stays on its first picture, and silent, whatever it says.
        entries.push_back({"arrowCursor", 19, 1,
                           fields({{32, 100}, {16, 8}, {16, 12}, {32, 80}, {32, ref(29)}, {16, 505}, {16, 10000}})});
        // What Scrappy says with no Snacks.
        entries.push_back(
            {"theScrappyNoScoobySnackSoundPool", 21, 2, fields({{16, 478}, {16, 10000}, {16, 479}, {16, 10000}})});
        // The toolbar, its points from its box's corner at (0, 410): its
        // slots, the Snack box, the count's digits, Scrappy, the diary, and
        // three items' pictures, and the van.
        entries.push_back({"theToolbarInfo", 22, 11,
                           fields({{16, 0}, {32, ref(35)}, {32, 0},       {16, 3}, {32, ref(36)}, {32, 0},
                                   {16, 5}, {32, ref(37)}, {32, 0},       {16, 6}, {32, ref(39)}, {32, 0},
                                   {16, 7}, {16, 35},      {16, 42},      {32, 0}, {16, 8},       {32, ref(40)},
                                   {32, 0}, {16, 9},       {32, ref(42)}, {32, 0}, {16, 10},      {32, ref(43)},
                                   {32, 0}, {16, 10},      {32, ref(44)}, {32, 0}, {16, 4},       {32, ref(45)},
                                   {32, 0}, {16, 10},      {32, ref(47)}, {32, 0}})});
        entries.push_back(
            {"toolbarInfo", 23, 1,
             fields({{16, 0}, {16, 410}, {16, 640}, {16, 480}, {32, uint32_t(-520)}, {32, 30}, {32, 15}})});
        entries.push_back({"theSlots", 24, 1,
                           fields({{16, 1538},
                                   {16, 10000},
                                   {16, 1539},
                                   {16, 10000},
                                   {16, 476},
                                   {16, 5},
                                   {16, 430},
                                   {16, 5},
                                   {16, 380},
                                   {16, 5},
                                   {16, 330},
                                   {16, 5},
                                   {16, 201},
                                   {16, 301}})});
        entries.push_back({"snackBoxInstance", 25, 1, fields({{32, ref(38)}, {16, 10}, {16, 2}, {16, 201}})});
        entries.push_back(animation("TOOLBAR_SS", {{0},
                                                   {1, 1},
                                                   {2, 1},
                                                   {3},
                                                   {5, 1, 100},
                                                   {6, 0, 1, 0, 0},
                                                   {7, 1602, 10000},
                                                   {5, 231, 100},
                                                   {6, 0, 1, 0, 0},
                                                   {7, 1611, 10000},
                                                   {5, 232, 100},
                                                   {6, 0, 1, 0, 0},
                                                   {7, 1605, 10000},
                                                   {5, 0, 100},
                                                   {10, 0},
                                                   {5, 32767, 65535}}));
        Writer digits;
        for (uint16_t d = 0; d < 10; ++d)
            for (uint16_t v : {d, uint16_t(d == 0 ? 1601 : 1591 + d), uint16_t(10000), uint16_t(0), uint16_t(0)})
                digits.u16(v);
        entries.push_back({"boxNumbers", 26, 10, digits.out});
        entries.push_back(
            {"theToolbarAvatarInstance", 3, 1, fields({{32, ref(41)}, {16, 90}, {16, 0}, {16, 201}, {32, 0}})});
        // Scrappy, with Daphne's animation and mouths.
        entries.push_back({"scrappyAvatar", 4, 6,
                           fields({{16, 0},
                                   {32, 0},
                                   {32, 0},
                                   {16, 1},
                                   {32, ref(1)},
                                   {32, 0},
                                   {16, 3},
                                   {32, 1},
                                   {32, 0},
                                   {16, 6},
                                   {32, ref(9)},
                                   {32, 0},
                                   {16, 6},
                                   {32, ref(10)},
                                   {32, 0},
                                   {16, 6},
                                   {32, ref(11)},
                                   {32, 0}})});
        entries.push_back({"diaryPicture", 27, 1, fields({{16, 1525}, {16, 10000}, {16, 280}, {16, 5}})});
        entries.push_back({"scarabLeftHalf", 28, 1, fields({{32, 0}, {16, 1529}, {16, 10000}})});
        entries.push_back({"papyrus", 28, 1, fields({{32, 5}, {16, 1520}, {16, 10000}})});
        // The van: standing, starting and braking.
        entries.push_back({"mysteryMachineInstance", 25, 1, fields({{32, ref(46)}, {16, 530}, {16, 8}, {16, 201}})});
        entries.push_back(animation("TOOLBAR_MM", {{0},
                                                   {1, 1},
                                                   {2, 1},
                                                   {3},
                                                   {5, 226, 100},
                                                   {6, 0, 1, 0, 0},
                                                   {7, 1585, 10000},
                                                   {5, 227, 100},
                                                   {6, 0, 1, 0, 0},
                                                   {7, 1577, 10000},
                                                   {5, 229, 100},
                                                   {6, 0, 1, 0, 0},
                                                   {7, 1586, 10000},
                                                   {5, 32767, 65535}}));
        entries.push_back({"charcoalPapyrus", 28, 1, fields({{32, 6}, {16, 1523}, {16, 10000}})});
    }
    // Clicked, Daphne says 121 playing her part 6, then 122 playing 7.
    const uint32_t dialog = uint32_t(entries.size());
    entries.push_back({"daphneAvatarDialog", uint16_t(classes.size() - 1), 2,
                       fields({{32, 6}, {16, 121}, {16, 10000}, {32, 7}, {16, 122}, {16, 10000}})});
    entries[3].data = fields({{32, ref(4)}, {16, 423}, {16, 200}, {16, 301}, {32, ref(dialog)}});
    if (!pairs.empty()) {
        classes.emplace_back("ObjectAndSequence", 8);
        std::vector<std::pair<int, uint32_t>> rows;
        for (const auto &[o, n] : pairs)
            rows.insert(rows.end(), {{32, o}, {32, n}});
        const std::vector<uint8_t> record = fields({{16, 18}, {32, ref(uint32_t(entries.size()))}, {32, 0}});
        entries[2].data.insert(entries[2].data.end(), record.begin(), record.end());
        ++entries[2].records;
        entries.push_back(
            {"theDigSiteObjectSequences", uint16_t(classes.size() - 1), uint32_t(pairs.size()), fields(rows)});
    }
    // Daphne's line, then after half a second line 331 of someone not in
    // the scene, a wait for both, and flag 3 set.
    entries.push_back(
        {"theDigSiteSequenceTwoLines", 7, 8,
         fields({{16, 0}, {32, person}, {32, 0},  {16, 1}, {16, 330}, {16, 0},   {32, 0}, {16, 34}, {32, 500},
                 {32, 0}, {16, 0},      {32, 2},  {32, 0}, {16, 1},   {16, 331}, {16, 0}, {32, 0},  {16, 33},
                 {32, 0}, {32, 0},      {16, 31}, {32, 3}, {32, 0},   {16, 32},  {32, 1}, {32, 0}})});
    std::vector<Entry> typed = entries;
    typed[1].cls = 1;
    typed[6].cls = 1;
    if (object)
        typed[38].cls = typed[46].cls = 1;
    return makeScripts(classes, typed);
}

void testScene(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", digSite()));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    SceneStill still;
    CHECK(!readSceneStill(file, 0, still));
    CHECK(still.background.index == 42 && still.background.file == 0);
    // By depth: the tent and the charcoal at 201, as listed, then Daphne
    // at her point plus her body's, when her standing part first shows.
    CHECK(still.pieces.size() == 3);
    if (still.pieces.size() == 3) {
        CHECK(still.pieces[0].picture.index == 67 && still.pieces[0].x == 393 && still.pieces[0].y == 164);
        CHECK(still.pieces[0].from == "DSclickTent");
        CHECK(still.pieces[1].picture.index == 1504 && still.pieces[1].x == 581 && still.pieces[1].depth == 201);
        CHECK(still.pieces[2].picture.index == 229 && still.pieces[2].x == 423 && still.pieces[2].y == 200);
        CHECK(still.pieces[2].depth == 301 && still.pieces[2].from == "daphneAAvatar");
    }
    CHECK(!readSceneStill(file, 2, still) && still.pieces.size() == 3);

    SceneLayout layout;
    CHECK(!readSceneLayout(file, 0, layout) && layout.actors.size() == 3);
    if (layout.actors.size() == 3) {
        CHECK(layout.actors[0].character && layout.actors[0].animation == 1);
        CHECK(layout.actors[0].mark == kStandingMark && layout.actors[0].x == 423);
        CHECK(!layout.actors[1].character && layout.actors[1].animation == 6 &&
              layout.actors[1].mark == kClickableStillMark && layout.actors[1].clickParts == 3);
        CHECK(layout.actors[0].clickLines.size() == 2 && layout.actors[0].clickLines[1].first == 7 &&
              layout.actors[0].clickLines[1].second.index == 122);
        CHECK(layout.actors[2].animation < 0 && layout.actors[2].picture.index == 1504);
    }
    // Daphne's standing part ends, and she stands again; she has no
    // idle parts to play.
    ScenePlayer scene;
    CHECK(!scene.open(file, 0));
    for (int step = 0; step < 100; ++step)
        scene.advance(100);
    const std::vector<ScenePiece> playing = scene.pieces();
    CHECK(playing.size() == 3 && scene.background().index == 42);
    if (playing.size() == 3)
        CHECK(playing[2].picture.index == 229 && playing[2].x == 423 && playing[2].depth == 301);

    CHECK(layout.actors[0].lips.size() == 3 && layout.actors[0].lipsEvery == 80);
    CHECK(layout.actors[0].lipsLayer == 1 && layout.actors[0].lips[1].below == 6);

    // The line takes a second, and the place of Daphne's part: the
    // charcoal goes when it has ended. She talks while it plays, her
    // mouth opening a shape a tick to the loudest, and stands again when
    // it ends.
    CHECK(scene.run(3));
    CHECK(!scene.run(8, [](const ResourceRef &line) {
        return ScenePlayer::LineSound{line.index == 330 ? 1000u : 0u, {0, 0, 9, 9, 9, 9, 9, 9}};
    }));
    CHECK(scene.running());
    auto mouth = [&scene]() -> int {
        for (const ScenePiece &p : scene.pieces())
            if (p.picture.index >= 480 && p.picture.index <= 482)
                return p.x == 423 + 17 && p.y == 200 ? int(p.picture.index) : -1;
        return 0;
    };
    CHECK(mouth() == 480);
    scene.advance(80);
    CHECK(mouth() == 481);
    scene.advance(80);
    CHECK(mouth() == 482);
    scene.advance(240); // past the lips' values: shut again, a shape a tick
    CHECK(mouth() == 480);
    scene.advance(590);
    CHECK(scene.running() && scene.pieces().size() == 4);
    scene.advance(20);
    CHECK(!scene.running() && scene.pieces().size() == 2);
    const std::vector<std::string> notes = scene.takeNotes();
    CHECK(notes.size() == 4);
    if (notes.size() == 4) {
        CHECK(notes[0] == "10.0 s: runs theDigSiteSequencePickUpCharcoal");
        CHECK(notes[1] == "10.0 s: person 3 says line 330 in file 0");
        CHECK(notes[2] == "11.0 s: gives item 2" && notes[3] == "11.0 s: flag 3 = 1");
    }
    CHECK(scene.takeNotes().empty());
    const std::vector<SceneLine> lines = scene.takeLines();
    CHECK(lines.size() == 1);
    if (lines.size() == 1)
        CHECK(lines[0].line.index == 330 && lines[0].speaker == 3 && lines[0].at == 10000);
    CHECK(scene.takeLines().empty());
    CHECK(readSceneStill(file, 3, still)); // not a scene

    // The film takes half a second, and the flag waits for it.
    CHECK(!scene.run(12, {}, [](const ResourceRef &film) { return film.index == 5 && film.file == 1000 ? 500u : 0u; }));
    CHECK(scene.film() && scene.film()->index == 5 && scene.filmTime() == 0);
    scene.advance(300);
    CHECK(scene.film() && scene.filmTime() == 300 && scene.running());
    scene.advance(200);
    CHECK(!scene.film() && !scene.running());
    const std::vector<std::string> filmNotes = scene.takeNotes();
    // Then the next clue, the first of flags 67 to 72, and flag 66; with
    // no music, steps 15 and 16 do nothing.
    CHECK(filmNotes.size() == 6);
    if (filmNotes.size() == 6)
        CHECK(filmNotes[1] == "11.0 s: plays film 5 in file 1000" && filmNotes[2] == "11.5 s: flag 3 = 1" &&
              filmNotes[3] == "11.5 s: gives the next clue" && filmNotes[4] == "11.5 s: flag 67 = 1" &&
              filmNotes[5] == "11.5 s: flag 66 = 1");
    const std::vector<SceneFilm> films = scene.takeFilms();
    CHECK(films.size() == 1 && films[0].film.file == 1000 && films[0].at == 11010);
    // With all six clues found, only flag 66 is set.
    CHECK(scene.takeMusic().empty());
    for (uint32_t clue = 68; clue <= 72; ++clue)
        scene.setFlag(clue, true);
    scene.setFlag(66, false);
    CHECK(!scene.run(12));
    const std::vector<std::string> allFound = scene.takeNotes();
    CHECK(allFound.size() == 5 && allFound[3] == "11.5 s: gives the next clue" &&
          allFound[4] == "11.5 s: flag 66 = 1" && scene.flag(66));
    (void)scene.takeFilms();
    // Without a length it takes no time.
    CHECK(!scene.run(12));
    CHECK(!scene.film() && !scene.running());

    // The flag waits for the whole-screen animation, a frame of 100 ms.
    (void)scene.takeNotes();
    CHECK(!scene.run(14));
    scene.advance(60);
    CHECK(scene.running());
    scene.advance(60);
    CHECK(!scene.running());
    const std::vector<std::string> tentNotes = scene.takeNotes();
    CHECK(tentNotes.size() == 3);
    if (tentNotes.size() == 3)
        CHECK(tentNotes[1] == "11.5 s: plays DSclickTent" && tentNotes[2] == "11.6 s: flag 3 = 1");

    // Another's line doesn't end Daphne's, so the wait is for hers, to 1 s,
    // past the second's end at 0.7 s.
    (void)scene.takeNotes();
    scene.setFlag(3, false);
    CHECK(!scene.run(size_t(file.find("theDigSiteSequenceTwoLines")), [](const ResourceRef &line) {
        return ScenePlayer::LineSound{line.index == 330 ? 1000u : 200u, {}};
    }));
    scene.advance(500);
    CHECK(scene.takeLines().size() == 2);
    scene.advance(480);
    CHECK(scene.running());
    scene.advance(40);
    CHECK(!scene.running() && scene.flag(3));

    ScriptAnimation anim;
    std::vector<ScenePiece> layers;
    CHECK(!file.readAnimation(1, anim));
    CHECK(!animationStill(anim, 0, layers) && layers.size() == 1 && layers[0].picture.index == 325);
    CHECK(animationStill(anim, 9, layers));
}

// Scooby's line waits for the cue in his standing loop, 83 ms into each
// 166, where anyone else's starts at once.
// Steps 6, 13 and 14 on the scene's animating object, and 17 and 19 on
// its idle sequences.
void testObjects(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", digSite(3, true)));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    ScenePlayer scene;
    CHECK(!scene.open(file, 0));
    auto tents = [&scene]() {
        size_t n = 0;
        for (const ScenePiece &p : scene.pieces())
            n += p.from == "DSclickTent" && p.depth == 250;
        return n;
    };
    CHECK(tents() == 1 && scene.layout().idleSequences.empty());
    CHECK(!scene.run(16));
    CHECK(tents() == 1 && scene.takeNotes().size() == 1);
    CHECK(scene.layout().idleSequences == std::vector<uint32_t>{5});
    // Without its part, the step after says so.
    CHECK(writeFile(tmp / "Mummy.mms", digSite(3, false)));
    CHECK(!file.open(tmp / "Mummy.mms") && !scene.open(file, 0) && !scene.run(16));
    const std::vector<std::string> notes = scene.takeNotes();
    CHECK(notes.size() == 4 && notes[1] == "0.0 s: no object 9" && notes[3] == "0.0 s: object 9 has no part 1");
}

// Whether `notes` say sequence `name` was run.
bool ran(const std::vector<std::string> &notes, const std::string &name) {
    return std::any_of(notes.begin(), notes.end(),
                       [&name](const std::string &n) { return n == "0.0 s: runs " + name; });
}

// The scene the game makes for a place, by the game's state: the camp's
// one, the souvenir stall's two by flag 86, the boat dock's three by the
// scarab held, flag 2 and variable 23; and the place of each.
void testPlaces(const stdfs::path &tmp) {
    std::vector<uint8_t> app(204, 0);
    const auto at = [&app](size_t offset, uint32_t value) {
        for (size_t b = 0; b < 4; ++b)
            app[offset + b] = uint8_t(value >> (8 * b));
    };
    at(0x00, ref(2));
    at(0x08, ref(3));
    at(0x0c, ref(4));
    at(0x54, ref(5));
    at(0x58, ref(6));
    at(0x5c, ref(7));
    CHECK(writeFile(tmp / "Mummy.mms", makeScripts({{"MummyApplication", 204}, {"GenericScene", 4}},
                                                   {{"theMummyApplication", 0, 1, app},
                                                    {"Daphne_A", 1, 1, fields({{32, 0}})},
                                                    {"theGameCenterScene", 1, 1, fields({{32, 0}})},
                                                    {"theSouvenirWithJosephScene", 1, 1, fields({{32, 0}})},
                                                    {"theSouvenirWithoutJosephScene", 1, 1, fields({{32, 0}})},
                                                    {"theBoatDockNoPullyScene", 1, 1, fields({{32, 0}})},
                                                    {"theBoatDockPullyCompletedScene", 1, 1, fields({{32, 0}})},
                                                    {"theBoatDockEmptyScene", 1, 1, fields({{32, 0}})}})));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    ScenePlayer game;
    CHECK(placeScene(file, 12, game) == 2 && placeScene(file, 13, game) == 3);
    game.setFlag(86, true);
    CHECK(placeScene(file, 13, game) == 4);
    CHECK(placeScene(file, 28, game) == 7);
    game.setItem(0, true);
    CHECK(placeScene(file, 28, game) == 5);
    game.setVariable(23, 1);
    CHECK(placeScene(file, 28, game) == 6);
    game.setFlag(2, true);
    CHECK(placeScene(file, 28, game) == 7);
    CHECK(placeScene(file, 30, game) == -1 && placeScene(file, 99, game) == -1);
    CHECK(placeOf(file, 2) == 12u && placeOf(file, 4) == 13u && placeOf(file, 6) == 28u && !placeOf(file, 1));
}

// The first arrival plays only on the first visit, and the fright as
// the level's chance has it. The entrances and exits go by place, and an
// exit's first time by its flag, which the next scene keeps; the game
// goes out once an exit's sequence ends.
void testArrivalsAndExits(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", digSite(3, true)));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    ScenePlayer scene;
    CHECK(!scene.open(file, 0));
    CHECK(scene.layout().firstArrival == 1u && scene.layout().fright == 2u);
    // Its music starts as it opens, and plays on as it opens again; the
    // film's sequence stops it, then plays it again from its start.
    std::vector<SceneMusic> music = scene.takeMusic();
    CHECK(music.size() == 1 && music[0].music && music[0].music->index == 1142 && music[0].music->file == 0);
    CHECK(!scene.open(file, 0) && scene.takeMusic().empty());
    CHECK(!scene.run(12));
    music = scene.takeMusic();
    CHECK(music.size() == 2 && !music[0].music && music[1].music && music[1].music->index == 1142);
    CHECK(!scene.open(file, 0) && scene.takeMusic().empty());
    scene.setFlag(3, false);
    CHECK(scene.layout().entrances.size() == 2 && scene.layout().departures.size() == 3);
    CHECK(scene.layout().firstDepartures.size() == 1 && scene.layout().firstDepartures[0].flag == 15);
    CHECK(!scene.arrive(std::nullopt, false) && !scene.running());
    CHECK(scene.arrive(27, true));
    auto first = [&scene]() {
        const std::vector<std::string> notes = scene.takeNotes();
        return notes.empty() ? std::string() : notes[0];
    };
    CHECK(first() == "0.0 s: runs theDigSiteSequenceTent");
    CHECK(!scene.open(file, 0));
    for (int i = 0; i < 20; ++i)
        CHECK(!scene.tryFright(0));
    CHECK(scene.tryFright(1));
    CHECK(first() == "0.0 s: runs theDigSiteSequenceFilm");

    CHECK(!scene.open(file, 0) && scene.arrive(27, false));
    std::vector<std::string> notes = scene.takeNotes();
    CHECK(ran(notes, "theDigSiteSequenceTent") || ran(notes, "theDigSiteSequenceFilm"));
    CHECK(!scene.flag(15) && scene.leave(27) && scene.flag(15));
    notes = scene.takeNotes();
    CHECK(notes.size() >= 2 && notes[0] == "0.0 s: flag 15 = 1" && notes[1] == "0.0 s: runs theDigSiteSequenceObjects");
    for (int i = 0; i < 5; ++i) {
        CHECK(!scene.open(file, 0) && scene.flag(15) && scene.leave(27));
        CHECK(first() == "0.0 s: runs theDigSiteSequenceTent");
    }
    // The game goes out to the exit's place once its sequence ends, or at
    // once without one; only a look at the sequence, it stays.
    CHECK(!scene.takePlace());
    scene.advance(5000);
    CHECK(!scene.running() && scene.takePlace() == 27u);
    CHECK(!scene.open(file, 0) && scene.leave(27, false));
    scene.advance(5000);
    CHECK(!scene.takePlace());
    CHECK(!scene.open(file, 0) && scene.leave(5) && first() == "0.0 s: runs theDigSiteSequenceFilm");
    scene.advance(5000);
    CHECK(scene.takePlace() == 5u);
    CHECK(!scene.leave(9) && scene.takePlace() == 9u && !scene.arrive(9, false));
    // Clearing the flag makes the next exit to 27 the first again.
    scene.setFlag(15, false);
    CHECK(!scene.open(file, 0) && scene.leave(27));
    notes = scene.takeNotes();
    CHECK(notes.size() >= 2 && notes[1] == "0.0 s: runs theDigSiteSequenceObjects");

    // A scene without them plays none.
    CHECK(writeFile(tmp / "Mummy.mms", digSite()));
    CHECK(!file.open(tmp / "Mummy.mms") && !scene.open(file, 0));
    CHECK(!scene.arrive(27, true) && !scene.tryFright(2) && !scene.leave(27) && !scene.running());
}

// The scene's logic statements pick what plays for a click, an item and
// an exit, and on entering, before the entrance sequences; the
// conditions are as the game tests them.
void testLogic(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", digSite(3, true)));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    ScenePlayer scene;
    CHECK(!scene.open(file, 0));
    CHECK(scene.layout().logic.size() == 2 && scene.layout().startup.size() == 1);
    CHECK(scene.layout().logic[0].name == "theDigSiteOnClickOnTent" && scene.layout().logic[1].terms.size() == 4);
    auto first = [&scene]() {
        const std::vector<std::string> notes = scene.takeNotes();
        return notes.empty() ? std::string() : notes[0];
    };
    SceneEvent click;
    click.target = SceneEvent::kObject;
    click.object = 9;
    CHECK(scene.happen(click) && first() == "0.0 s: runs theDigSiteSequencePickUpCharcoal");
    // Picking it up gave item 2, so the exit to 27 plays the film, and its
    // first-time flag is left clear.
    CHECK(scene.hasItem(2) && !scene.open(file, 0) && scene.leave(27));
    CHECK(first() == "0.0 s: runs theDigSiteSequenceFilm" && !scene.flag(15));
    click.object = 7;
    CHECK(!scene.happen(click));
    SceneEvent used = click;
    used.what = SceneEvent::kItemUsed;
    used.object = 9;
    CHECK(!scene.happen(used));
    // Flag 3, set by picking it up, runs the start-up before the entrance.
    CHECK(scene.flag(3) && !scene.open(file, 0) && scene.arrive(27, false));
    const std::vector<std::string> notes = scene.takeNotes();
    CHECK(!notes.empty() && notes[0] == "0.0 s: runs theDigSiteSequenceObjects");
    CHECK(ran(notes, "theDigSiteSequenceTent") || ran(notes, "theDigSiteSequenceFilm"));

    auto holds = [&scene](std::vector<LogicTerm> terms, const SceneEvent &event = {}) {
        terms.push_back({14, 77});
        return scene.evaluate({"rule", std::move(terms)}, event) == 77;
    };
    scene.setVariable(18, 2);
    CHECK(holds({{8, 0}, {9, 18}, {11, 2}}) && !holds({{8, 1}, {9, 18}, {11, 2}}));
    CHECK(holds({{8, 2}, {11, 1}, {9, 18}}) && holds({{8, 3}, {9, 18}, {11, 2}}) && !holds({{8, 4}, {9, 18}, {11, 2}}));
    CHECK(holds({{8, 5}, {9, 18}, {11, 2}}) && !holds({{8, 9}, {9, 18}, {11, 2}}));
    CHECK(holds({{8, 2}, {9, 99}, {11, 1}}) && !holds({{8, 0}, {9, 18}}));
    CHECK(holds({{8, 0}, {10, 3}, {12, 0x101}}) && holds({{8, 0}, {10, 99}, {12, 0}}));
    CHECK(holds({{8, 0}, {13, 0}, {12, 0}}) && holds({{6, 2}, {7, 5}}) && !holds({{7, 2}}));
    SceneEvent entered;
    entered.what = SceneEvent::kEntered;
    entered.place = 27;
    CHECK(holds({{0, 3}, {5, 27}}, entered) && !holds({{0, 0}}, entered) && !holds({{4, 27}}, entered));
    SceneEvent person;
    person.what = SceneEvent::kItemUsed;
    person.target = SceneEvent::kPerson;
    person.person = 4;
    person.item = 6;
    CHECK(holds({{0, 1}, {1, 6}, {2, 4}}, person) && !holds({{1, 5}}, person) && !holds({{3, 4}}, person));
    CHECK(scene.evaluate({"none", {{0, 0}}}, {}) == -1);
}

// A click is on the frontmost of what's drawn there, where its picture
// isn't clear, or an exit's box.
// What can be clicked plays its parts in turn, 2 to 4, and isn't tried
// against the rules; Daphne, clicked with no rule to take it, says her
// click lines in turn, as she has no idle parts.
void testClickables(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", digSite(3)));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    ScenePlayer scene;
    CHECK(!scene.open(file, 0));
    image::Image square;
    square.w = square.h = 20;
    square.rgba.assign(20 * 20 * 4, 255);
    const ScenePlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    const auto clickTent = [&]() {
        CHECK(!scene.clickAt(400, 170, pictureOf));
        const std::vector<std::string> notes = scene.takeNotes();
        if (notes.empty() || notes[0].find("clicks object 1") == std::string::npos)
            return std::string("no click");
        return notes.size() == 2 ? notes[1].substr(notes[1].find(": ") + 2) : std::string();
    };
    // Not while its first part plays; the fixture's tent has no parts past
    // it, so each is noted.
    CHECK(clickTent().empty());
    scene.advance(200);
    (void)scene.takeNotes();
    CHECK(clickTent() == "DSclickTent has no part 2");
    CHECK(clickTent() == "DSclickTent has no part 3");
    CHECK(clickTent() == "DSclickTent has no part 4");
    CHECK(clickTent() == "DSclickTent has no part 2");

    const ScenePlayer::LineInfo second = [](const ResourceRef &) { return ScenePlayer::LineSound{1000, {}}; };
    scene.setSounds(second, {});
    CHECK(!scene.clickAt(430, 205, pictureOf));
    std::vector<SceneLine> lines = scene.takeLines();
    CHECK(lines.size() == 1 && lines[0].line.index == 121 && lines[0].speaker == 3);
    // Not while she is still saying it.
    CHECK(!scene.clickAt(430, 205, pictureOf) && scene.takeLines().empty());
    // Once it ends, and she stands again.
    scene.advance(1200);
    CHECK(!scene.clickAt(430, 205, pictureOf));
    lines = scene.takeLines();
    CHECK(lines.size() == 1 && lines[0].line.index == 122);
}

void testClicks(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", digSite(3, true)));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    ScenePlayer scene;
    CHECK(!scene.open(file, 0));
    CHECK(scene.layout().exits.size() == 1 && scene.layout().exits[0].depth == 100);
    CHECK(scene.layout().exits[0].right == 640 && scene.layout().exits[0].cursor == 153);
    // Every picture 20 by 20, its left column clear.
    image::Image square;
    square.w = square.h = 20;
    square.rgba.assign(20 * 20 * 4, 255);
    for (int y = 0; y < 20; ++y)
        square.pixel(0, y)[3] = 0;
    const ScenePlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    const auto at = [&scene](const std::string &from) {
        for (const ScenePiece &p : scene.pieces())
            if (p.from == from)
                return p;
        return ScenePiece{};
    };
    const ScenePiece charcoal = at("theDigSitePictureObjects 7");
    SceneEvent e = scene.hit(charcoal.x + 5, charcoal.y + 5, pictureOf);
    CHECK(e.target == SceneEvent::kObject && e.object == 7);
    CHECK(scene.hit(charcoal.x, charcoal.y + 5, pictureOf).target == SceneEvent::kNothing);
    // The tent is clickable 1, and animating object 9 at 250 in front of it.
    const ScenePiece tent = at("DSclickTent");
    e = scene.hit(tent.x + 5, tent.y + 5, pictureOf);
    CHECK(e.target == SceneEvent::kObject && e.object == 9);
    const ScenePiece daphne = at("daphneAAvatar");
    e = scene.hit(daphne.x + 5, daphne.y + 5, pictureOf);
    CHECK(e.target == SceneEvent::kPerson && e.person == 3);
    e = scene.hit(200, 470, pictureOf);
    CHECK(e.target == SceneEvent::kExit && e.place == 27);
    CHECK(scene.hit(200, 362, pictureOf).target == SceneEvent::kNothing);
    CHECK(scene.hit(200, 470, {}).target == SceneEvent::kExit);

    // Each shows its own cursor, and a held item its own over anything.
    CHECK(scene.cursorAt(charcoal.x + 5, charcoal.y + 5, pictureOf) == kPawCursor);
    CHECK(scene.cursorAt(tent.x + 5, tent.y + 5, pictureOf) == kArrowCursor);
    CHECK(scene.cursorAt(daphne.x + 5, daphne.y + 5, pictureOf) == kPawCursor);
    CHECK(scene.cursorAt(200, 470, pictureOf) == 153 && scene.cursorAt(200, 362, pictureOf) == kArrowCursor);
    CHECK(scene.cursorAt(200, 470, pictureOf, 5) == 143 && scene.cursorAt(200, 362, pictureOf, 0) == 138);
    std::vector<GameCursor> cursors;
    CHECK(!readCursors(file, cursors) && cursors.size() == 2);
    CHECK(cursors[1].number == 100 && cursors[1].every == 0 && cursors[1].pictures.size() == 2);
    CHECK(cursors[0].number == 153 && cursors[0].hotX == 11 && cursors[0].hotY == 37 && cursors[0].every == 80);
    CHECK(cursors[0].pictures.size() == 2 && cursors[0].pictures[1].index == 1466 &&
          cursors[0].pictures[1].file == 10000);
    CHECK(cursors[0].sound && cursors[0].sound->index == 504 && cursors[0].sound->file == 10000 && !cursors[1].sound);

    // Clicking the exit takes it; while that plays, a click does nothing.
    CHECK(scene.clickAt(200, 470, pictureOf));
    std::vector<std::string> notes = scene.takeNotes();
    CHECK(notes.size() >= 2 && notes[0] == "0.0 s: clicks the exit to place 27" && scene.flag(15));
    CHECK(!scene.open(file, 0) && !scene.clickAt(5, 5, pictureOf));
    CHECK(scene.takeNotes() == std::vector<std::string>{"0.0 s: clicks nothing"});
    scene.setSounds([](const ResourceRef &) { return ScenePlayer::LineSound{1000, {}}; }, {});
    CHECK(scene.clickAt(tent.x + 5, tent.y + 5, pictureOf) &&
          ran(scene.takeNotes(), "theDigSiteSequencePickUpCharcoal"));
    CHECK(scene.running() && !scene.clickAt(5, 5, pictureOf) && scene.takeNotes().empty());
    CHECK(scene.cursorAt(tent.x + 5, tent.y + 5, pictureOf) == kNoCursor);
    CHECK(!scene.open(file, 0) && !scene.clickAt(200, 470, pictureOf, 5));
    notes = scene.takeNotes();
    CHECK(!notes.empty() && notes[0] == "0.0 s: uses item 5 on the exit to place 27");
}

// In help mode, Scrappy says what a character, an exit or a picture
// object is, and help mode ends.
void testHelp(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", digSite(3, true)));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    ScenePlayer scene;
    CHECK(!scene.open(file, 0));
    CHECK(scene.layout().exits[0].help && scene.layout().exits[0].help->index == 405);
    image::Image square;
    square.w = square.h = 20;
    square.rgba.assign(20 * 20 * 4, 255);
    const ScenePlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    ScenePiece daphne;
    ScenePiece charcoal;
    for (const ScenePiece &p : scene.pieces()) {
        if (p.from == "daphneAAvatar")
            daphne = p;
        if (p.from == "theDigSitePictureObjects 7")
            charcoal = p;
    }
    scene.setSounds([](const ResourceRef &) { return ScenePlayer::LineSound{1000, {}}; }, {});

    scene.setHelping(true);
    CHECK(scene.cursorAt(daphne.x + 5, daphne.y + 5, pictureOf) == kHelpCursor);
    CHECK(scene.cursorAt(200, 470, pictureOf) == kHelpCursor);
    CHECK(scene.cursorAt(charcoal.x + 5, charcoal.y + 5, pictureOf) == kNoHelpCursor);
    CHECK(scene.cursorAt(200, 362, pictureOf) == kNoHelpCursor);
    CHECK(!scene.clickAt(daphne.x + 5, daphne.y + 5, pictureOf) && !scene.helping());
    std::vector<SceneLine> lines = scene.takeLines();
    CHECK(lines.size() == 1 && lines[0].speaker == 0 && lines[0].line.index == 464);
    // While Scrappy speaks, a click on an exit waits in help mode; on anything else, it ends.
    scene.setHelping(true);
    CHECK(!scene.clickAt(200, 470, pictureOf) && scene.helping() && scene.takeLines().empty());
    CHECK(!scene.clickAt(daphne.x + 5, daphne.y + 5, pictureOf) && !scene.helping() && scene.takeLines().empty());
    scene.advance(1000);
    scene.setHelping(true);
    CHECK(!scene.clickAt(200, 470, pictureOf) && !scene.helping());
    lines = scene.takeLines();
    CHECK(lines.size() == 1 && lines[0].line.index == 405);
    // Without a line, help just ends, and a click after it is a click.
    scene.advance(1000);
    scene.setHelping(true);
    CHECK(!scene.clickAt(charcoal.x + 5, charcoal.y + 5, pictureOf) && !scene.helping() && scene.takeLines().empty());
    (void)scene.takeNotes();
    (void)scene.clickAt(charcoal.x + 5, charcoal.y + 5, pictureOf);
    const std::vector<std::string> notes = scene.takeNotes();
    CHECK(!notes.empty() && notes[0] == "2.0 s: clicks object 7");
}

// A Scooby Snack is given to Scooby or Shaggy; without one, Scrappy says so.
void testSnack(const stdfs::path &tmp) {
    // Daphne's place taken by Shaggy, person 4.
    CHECK(writeFile(tmp / "Mummy.mms", digSite(4, true)));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    ScenePlayer scene;
    CHECK(!scene.open(file, 0));
    image::Image square;
    square.w = square.h = 20;
    square.rgba.assign(20 * 20 * 4, 255);
    const ScenePlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    ScenePiece shaggy;
    ScenePiece charcoal;
    for (const ScenePiece &p : scene.pieces()) {
        if (p.from == "daphneAAvatar")
            shaggy = p;
        if (p.from == "theDigSitePictureObjects 7")
            charcoal = p;
    }
    scene.setSounds([](const ResourceRef &) { return ScenePlayer::LineSound{1000, {}}; }, {});

    // No Snacks: Scrappy's lines in turn, and none while one is said.
    CHECK(!scene.takeSnack() && !scene.snackHeld());
    std::vector<SceneLine> lines = scene.takeLines();
    CHECK(lines.size() == 1 && lines[0].speaker == 0 && lines[0].line.index == 478);
    CHECK(!scene.takeSnack() && scene.takeLines().empty());
    scene.advance(1000);
    CHECK(!scene.takeSnack());
    lines = scene.takeLines();
    CHECK(lines.size() == 1 && lines[0].line.index == 479);
    scene.advance(1000);

    // Held, it shows everywhere; a picture keeps it held, an exit puts it back.
    scene.setVariable(0, 2);
    CHECK(scene.takeSnack() && scene.snackHeld());
    CHECK(scene.cursorAt(200, 362, pictureOf) == kSnackCursor && scene.cursorAt(200, 470, pictureOf) == kSnackCursor);
    CHECK(!scene.clickAt(charcoal.x + 5, charcoal.y + 5, pictureOf) && scene.snackHeld());
    CHECK(!scene.clickAt(200, 470, pictureOf) && !scene.snackHeld() && scene.variable(0) == 2);
    (void)scene.takeNotes();
    CHECK(scene.takeSnack());
    (void)scene.clickAt(shaggy.x + 5, shaggy.y + 5, pictureOf);
    const std::vector<std::string> notes = scene.takeNotes();
    CHECK(!scene.snackHeld() && scene.variable(0) == 1);
    CHECK(!notes.empty() && notes[0] == "2.0 s: gives a Scooby Snack to person 4");
}

// A click on a picture object no rule takes plays a sequence paired with
// it (kind 18): the charcoal, object 7, with the tent's, which sets flag 3.
void testObjectSequences(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", digSite(3, true, "theDigSiteScene", {{7, 1}, {8, 3}})));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    ScenePlayer scene;
    CHECK(!scene.open(file, 0));
    CHECK(scene.layout().objectSequences.size() == 2 && scene.layout().objectSequences[1].number == 3);
    image::Image square;
    square.w = square.h = 20;
    square.rgba.assign(20 * 20 * 4, 255);
    const ScenePlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    ScenePiece charcoal;
    for (const ScenePiece &p : scene.pieces())
        if (p.from == "theDigSitePictureObjects 7")
            charcoal = p;
    scene.advance(3000);
    CHECK(!scene.flag(3));
    CHECK(scene.clickAt(charcoal.x + 5, charcoal.y + 5, pictureOf));
    for (int i = 0; i < 100 && scene.running(); ++i)
        scene.advance(100);
    CHECK(scene.flag(3));

    // With none paired, the click does nothing.
    CHECK(writeFile(tmp / "Mummy.mms", digSite(3, true)));
    CHECK(!file.open(tmp / "Mummy.mms"));
    ScenePlayer plain;
    CHECK(!plain.open(file, 0));
    plain.advance(3000);
    CHECK(!plain.clickAt(charcoal.x + 5, charcoal.y + 5, pictureOf) && !plain.flag(3));
}

// At the pyramid's entrance a Snack counts down variable 18 too, and the
// toolbar slides only when it reaches 0.
void testPyramidSnacks(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", digSite(4, true, "thePyramidEntranceScene")));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    ScenePlayer scene;
    CHECK(!scene.open(file, 0));
    image::Image square;
    square.w = square.h = 20;
    square.rgba.assign(20 * 20 * 4, 255);
    const ScenePlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    ScenePiece shaggy;
    for (const ScenePiece &p : scene.pieces())
        if (p.from == "daphneAAvatar")
            shaggy = p;
    scene.setSounds([](const ResourceRef &) { return ScenePlayer::LineSound{1000, {}}; }, {});
    scene.setVariable(0, 3);
    scene.setVariable(18, 2);
    scene.setToolbarUp(true);
    scene.advance(2000);
    const auto give = [&] {
        CHECK(scene.takeSnack());
        (void)scene.clickAt(shaggy.x + 5, shaggy.y + 5, pictureOf);
        scene.advance(3000);
    };
    give();
    CHECK(scene.variable(0) == 2 && scene.variable(18) == 1 && scene.toolbarUp() && !scene.toolbarSliding());
    give();
    CHECK(scene.variable(0) == 1 && scene.variable(18) == 0 && !scene.toolbarUp());
    give();
    CHECK(scene.variable(0) == 0 && scene.variable(18) == 0 && scene.toolbarUp());
}

// The toolbar: read from its records, its points from its box's corner;
// the items in the slots in the order given; the Snack count; the diary
// once flag 4 is set; and clicks on it.
void testToolbar(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", digSite(3, true)));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    ScenePlayer scene;
    CHECK(!scene.open(file, 0));
    CHECK(scene.layout().toolbar.has_value());
    const Toolbar &t = *scene.layout().toolbar;
    CHECK(t.corner.y == 410 && t.slots[0].x == 476 && t.slots[0].y == 415 && t.slots[3].x == 330);
    CHECK(t.count.x == 35 && t.count.y == 42 && t.digits.size() == 10 && t.digits[0].index == 1601);
    CHECK(t.items.size() == 3 && t.items.at(0).index == 1529 && t.animations.size() == 3);
    CHECK(t.van == 0 && t.snackBox == 1 && t.downX == -520 && t.step == 15 && t.stepEvery == 30);
    CHECK(t.animations[2].character && t.animations[2].person == 0 && t.animations[2].x == 90);
    image::Image square;
    square.w = square.h = 10;
    square.rgba.assign(10 * 10 * 4, 255);
    const ScenePlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    const auto find = [&](uint16_t picture, int x, int y) {
        for (const ScenePiece &p : scene.pieces(pictureOf))
            if (p.picture.index == picture && p.x == x && p.y == y)
                return true;
        return false;
    };

    // Down as the scene opens: only the van shows, at the left.
    CHECK(!scene.toolbarUp() && find(1585, 10, 418) && find(1538, 476 - 520, 415));
    scene.setToolbarUp(true);

    // Empty slots, the box at its count's part, the count's digits side by side, and no diary.
    CHECK(find(1538, 476, 415) && find(1538, 330, 415) && !find(1539, 476, 415));
    CHECK(find(1611, 10, 412));
    scene.setVariable(0, 12);
    scene.setFlag(4, true);
    CHECK(!find(1592, 35, 454) && !find(1525, 280, 415));
    scene.refillToolbar();
    CHECK(find(1592, 35, 454) && find(1593, 45, 454));
    CHECK(find(1525, 280, 415));

    // An item given fills the first slot; with it taken, the slot empties.
    scene.setItem(5, true);
    scene.setItem(0, true);
    scene.refillToolbar();
    CHECK(scene.items().size() == 2 && scene.items()[0] == 5);
    CHECK(find(1539, 476, 415) && find(1520, 476, 415) && find(1529, 430, 415));
    scene.setItem(5, false);
    scene.refillToolbar();
    CHECK(find(1529, 476, 415) && find(1538, 430, 415));

    // The toolbar's pieces come after the scene's, and the scene's hit test passes over them.
    CHECK(scene.pieces(pictureOf).back().picture.index == 1529);
    CHECK(scene.hit(95, 415, pictureOf).target == SceneEvent::kNothing);
    ToolbarHit hit = scene.toolbarAt(480, 420, pictureOf);
    CHECK(hit.part == ToolbarHit::kSlot && hit.slot == 0 && hit.item == 0u);
    CHECK(scene.toolbarAt(5, 420, pictureOf).part == ToolbarHit::kNone);
    CHECK(scene.toolbarAt(535, 420, pictureOf).part == ToolbarHit::kMysteryMachine);
    // The diary goes to its place, 11.
    const ToolbarHit diary = scene.toolbarAt(285, 420, pictureOf);
    CHECK(diary.part == ToolbarHit::kDiary);
    (void)scene.takeNotes();
    (void)scene.clickToolbar(diary, std::nullopt);
    CHECK(scene.takeNotes() == std::vector<std::string>{"0.0 s: goes to place 11"});
    CHECK(scene.cursorAt(480, 420, pictureOf) == kPawCursor);

    // A slot's item is held; then any click on the toolbar puts it back. Scrappy starts help mode,
    // and the Snack box takes a Snack.
    std::optional<uint32_t> held = scene.clickToolbar(hit, std::nullopt);
    CHECK(held == 0u);
    held = scene.clickToolbar(scene.toolbarAt(15, 415, pictureOf), held);
    CHECK(!held && !scene.snackHeld());
    CHECK(scene.toolbarAt(95, 415, pictureOf).part == ToolbarHit::kScrappy);
    (void)scene.clickToolbar(scene.toolbarAt(95, 415, pictureOf), std::nullopt);
    CHECK(scene.helping());
    (void)scene.clickToolbar(scene.toolbarAt(15, 415, pictureOf), std::nullopt);
    CHECK(!scene.helping());
    (void)scene.clickToolbar(scene.toolbarAt(15, 415, pictureOf), std::nullopt);
    CHECK(scene.snackHeld() && !find(1592, 35, 454));
    // Once the shake's cue 0 comes, the box stands again with its count.
    scene.advance(100);
    CHECK(scene.snackHeld() && find(1592, 35, 454));
    scene.dropSnack();
    CHECK(find(1592, 35, 454));
    CHECK(scene.takeSnack());

    // Scrappy says his lines on the toolbar, his mouth moving.
    scene.dropSnack();
    scene.setVariable(0, 0);
    scene.setSounds([](const ResourceRef &) { return ScenePlayer::LineSound{1000, {0, 9, 9, 9, 9}}; }, {});
    CHECK(!scene.takeSnack());
    CHECK(find(480, 90 + 17, 410));
    scene.advance(80);
    CHECK(find(482, 90 + 17, 410));

    // The main menu's button plays its sound, 961, and the menu, place 8,
    // comes once it ends; till then the cursor is hidden and clicks do
    // nothing. Escape goes at once.
    scene.advance(2000);
    // This toolbar has no main menu button; the hit stands for one.
    ToolbarHit menu;
    menu.part = ToolbarHit::kMainMenu;
    (void)scene.takeNotes();
    (void)scene.takeLines();
    (void)scene.takePlace();
    (void)scene.clickToolbar(menu, std::nullopt);
    const std::vector<SceneLine> sound = scene.takeLines();
    CHECK(sound.size() == 1 && sound[0].line.index == 961 && sound[0].speaker == kNoSpeaker);
    CHECK(scene.leavingForMenu() && scene.cursorAt(300, 200, pictureOf) == kNoCursor);
    CHECK(!scene.takePlace());
    (void)scene.clickToolbar(menu, std::nullopt);
    CHECK(scene.takeLines().empty());
    scene.advance(990);
    CHECK(!scene.takePlace());
    scene.advance(10);
    CHECK(scene.takePlace() == 8u && !scene.leavingForMenu());
    (void)scene.clickToolbar(menu, std::nullopt);
    scene.advance(100);
    scene.escape();
    CHECK(scene.takePlace() == 8u && !scene.leavingForMenu());
}

// The van slides the toolbar down and up, 15 pixels each 30 ms, the van
// braking on the way; an item given while it is down brings it up, and
// the slots show it once it is.
void testToolbarSlide(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", digSite(3, true)));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    ScenePlayer scene;
    CHECK(!scene.open(file, 0));
    image::Image square;
    square.w = square.h = 10;
    square.rgba.assign(10 * 10 * 4, 255);
    const ScenePlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    const auto vanAt = [&]() {
        for (const ScenePiece &p : scene.pieces(pictureOf))
            if (p.from == "TOOLBAR_MM")
                return std::make_pair(p.picture.index, p.x);
        return std::make_pair(uint16_t(0), 0);
    };

    // Up: from -520, a step at once, then one each 30 ms; braking once 120 pixels or less are left.
    (void)scene.clickToolbar(scene.toolbarAt(15, 420, pictureOf), std::nullopt);
    CHECK(scene.toolbarSliding() && vanAt() == std::make_pair(uint16_t(1577), 530 - 505));
    scene.advance(30 * 25);
    CHECK(vanAt() == std::make_pair(uint16_t(1577), 530 - 130));
    scene.advance(30);
    CHECK(vanAt() == std::make_pair(uint16_t(1586), 530 - 115));
    scene.advance(30 * 9);
    CHECK(scene.toolbarUp() && !scene.toolbarSliding() && vanAt() == std::make_pair(uint16_t(1585), 530));

    // Down: off the right edge, then on from the left, braking as it leaves, until only the van shows.
    (void)scene.clickToolbar(scene.toolbarAt(535, 420, pictureOf), std::nullopt);
    scene.advance(30 * 41);
    CHECK(vanAt().second == 530 + 630);
    scene.advance(30);
    CHECK(vanAt() == std::make_pair(uint16_t(1586), 530 - 640));
    scene.advance(30 * 8);
    CHECK(!scene.toolbarUp() && !scene.toolbarSliding() && vanAt() == std::make_pair(uint16_t(1585), 10));

    // The charcoal given while the papyrus is held: the two become item 6, and the toolbar comes up.
    scene.setItem(5, true);
    scene.refillToolbar();
    CHECK(!scene.run(8));
    const auto shows6 = [&]() {
        const std::vector<ScenePiece> drawn = scene.pieces(pictureOf);
        return std::any_of(drawn.begin(), drawn.end(), [](const ScenePiece &p) { return p.picture.index == 1523; });
    };
    while (!scene.toolbarSliding() && scene.running())
        scene.advance(10);
    CHECK(scene.toolbarSliding() && scene.hasItem(6) && !shows6());
    scene.advance(5000);
    CHECK(shows6());
    CHECK(scene.items().size() == 1 && scene.items()[0] == 6 && scene.toolbarUp());
    std::vector<ScenePiece> pieces = scene.pieces(pictureOf);
    CHECK(std::any_of(pieces.begin(), pieces.end(),
                      [](const ScenePiece &p) { return p.picture.index == 1523 && p.x == 476; }));
}

// An item no rule takes has the gang say the next of the scene's lines
// for it, in turn, once any line being said has ended.
void testWrongItem(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", digSite(3, true)));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    ScenePlayer scene;
    CHECK(!scene.open(file, 0));
    CHECK(scene.layout().wrongItemLines.size() == 3 && scene.layout().wrongItemLines[1].person == 9);
    scene.setSounds([](const ResourceRef &) { return ScenePlayer::LineSound{1000, {}}; }, {});
    SceneEvent used;
    used.what = SceneEvent::kItemUsed;
    used.target = SceneEvent::kObject;
    used.object = 7;
    used.item = 5;
    // Three in a row, each after the one before has ended; person 9's is
    // passed over, as they aren't here.
    std::vector<uint16_t> said;
    for (int i = 0; i < 3; ++i) {
        CHECK(!scene.happen(used));
        scene.advance(1100);
        for (const SceneLine &l : scene.takeLines())
            said.push_back(l.line.index);
    }
    CHECK(said.size() == 2 && said[0] != said[1]);
    CHECK((said[0] == 600 || said[0] == 602) && (said[1] == 600 || said[1] == 602));
    // Two more at once: the second waits for the first to end.
    CHECK(!scene.happen(used) && !scene.happen(used));
    const size_t now = scene.takeLines().size();
    scene.advance(1100);
    const size_t later = scene.takeLines().size();
    scene.advance(1100);
    CHECK(now + later + scene.takeLines().size() >= 1 && now <= 1 && later <= 1);
    // A rule that takes the item says nothing of it.
    (void)scene.takeNotes();
    used.object = 9;
    used.what = SceneEvent::kClick;
    CHECK(scene.happen(used));
    for (const std::string &n : scene.takeNotes())
        CHECK(n.find("says line 60") == std::string::npos);
    // Used at a point where nothing is.
    CHECK(!scene.open(file, 0) && !scene.clickAt(5, 5, {}, 5));
    const std::vector<SceneLine> lines = scene.takeLines();
    const std::vector<std::string> notes = scene.takeNotes();
    CHECK(notes.size() == 2 && notes[0] == "0.0 s: uses item 5 on nothing");
    CHECK((lines.size() == 1 && lines[0].speaker == 3) || notes[1] == "0.0 s: person 9 isn't here to say line 601");
}

void testScoobyWaits(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", digSite(1)));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    ScenePlayer scene;
    CHECK(!scene.open(file, 0));
    for (int step = 0; step < 100; ++step)
        scene.advance(100);
    CHECK(!scene.run(8, [](const ResourceRef &) { return ScenePlayer::LineSound{1000, {9}}; }));
    // Her standing loop has run since 0 s, so the cue comes at 10.043 s.
    scene.advance(40);
    CHECK(scene.takeLines().empty() && scene.running());
    scene.advance(10);
    const std::vector<SceneLine> lines = scene.takeLines();
    CHECK(lines.size() == 1 && lines[0].speaker == 1 && lines[0].at == 10040);
    scene.advance(1100);
    CHECK(!scene.running());

    // The idle timer starts again when the sequence ends, at 11.04 s:
    // four ticks with nobody to fidget, then the fifth for the scene's
    // first idle line, which Scooby says at his next cue.
    scene.advance(25000);
    CHECK(scene.takeLines().empty());
    scene.advance(200);
    const std::vector<SceneLine> idle = scene.takeLines();
    CHECK(idle.size() == 1 && idle[0].line.index == 331 && idle[0].speaker == 1 && idle[0].at == 36150);
}

void putBe16(std::vector<uint8_t> &out, uint32_t v) {
    out.push_back(uint8_t(v >> 8));
    out.push_back(uint8_t(v));
}

void putBe32(std::vector<uint8_t> &out, uint32_t v) {
    putBe16(out, v >> 16);
    putBe16(out, v & 0xffff);
}

// A pictures file numbered `number`, of `count` pictures of 4-byte
// pixels: one each, `colour(i)`, but for `big`, 640 by 480 of it.
std::vector<uint8_t> pictures(uint16_t number, size_t count, size_t big, Color (*colour)(size_t)) {
    std::vector<std::vector<uint8_t>> data(count);
    std::vector<uint8_t> table;
    putBe16(table, 12);
    for (size_t i = 0; i < count; ++i)
        table.push_back(32); // its kind
    for (size_t i = 0; i < count; ++i)
        table.push_back(0); // its flags: no palette, no runs
    for (size_t i = 0; i < count; ++i) {
        putBe16(table, i == big ? 480 : 1);
        putBe16(table, i == big ? 640 : 1);
    }
    for (size_t i = 0; i < count; ++i)
        putBe32(table, 0); // not packed
    for (size_t i = 0; i < count; ++i)
        table.push_back(0);
    for (size_t i = 0; i < count; ++i) {
        const Color c = colour(i);
        for (size_t px = 0; px < (i == big ? 640u * 480u : 1u); ++px)
            data[i].insert(data[i].end(), {0, c.r, c.g, c.b});
    }
    std::vector<uint8_t> out;
    const std::string tag = "MMFW Pictures";
    out.assign(tag.begin(), tag.end());
    out.resize(16);
    out.insert(out.end(), {'M', 'M'});
    putBe16(out, 3);
    putBe32(out, 0);
    putBe16(out, number);
    putBe32(out, 0);
    putBe32(out, 0);
    putBe16(out, uint32_t(count));
    uint32_t at = uint32_t(0x24 + (count + 1) * 4 + 2 + count * 36 + table.size());
    for (size_t i = 0; i < count; ++i) {
        putBe32(out, at);
        at += uint32_t(data[i].size());
    }
    putBe32(out, at);
    putBe16(out, 0);
    for (size_t i = 0; i < count; ++i) {
        const std::string name = "P" + std::to_string(i);
        for (size_t c = 0; c < 32; ++c)
            out.push_back(c < name.size() ? uint8_t(name[c]) : 0);
    }
    for (size_t i = 0; i < count; ++i)
        putBe32(out, 0);
    out.insert(out.end(), table.begin(), table.end());
    for (const auto &d : data)
        out.insert(out.end(), d.begin(), d.end());
    return out;
}

Color cdColour(size_t i) {
    return {uint8_t(i), 0, 0};
}

Color hdColour(size_t i) {
    return {uint8_t(i), uint8_t(i >> 8), 200};
}

bool pixelIs(const Surface &s, int x, int y, Color c) {
    const uint8_t *p = s.pixels.data() + (size_t(y) * size_t(s.w) + size_t(x)) * 4;
    return p[0] == c.r && p[1] == c.g && p[2] == c.b;
}

// The dig site's pictures: its background and the tent on the CD, the
// rest on the hard disk, as numbered there; no sounds or films.
void testPages(const stdfs::path &tmp) {
    GameData empty;
    const Error none = empty.open(tmp);
    CHECK(none && none.message.find("Mummy.mms") != std::string::npos);

    stdfs::create_directories(tmp / "cd");
    CHECK(writeFile(tmp / "Mummy.mms", digSite()));
    CHECK(writeFile(tmp / "HD.MMP", pictures(10000, 1505, 2000, hdColour)));
    CHECK(writeFile(tmp / "cd" / "Mummy.MMP", pictures(0, 68, 42, cdColour)));
    GameData data;
    CHECK(!data.open(tmp));
    CHECK(data.soundsError().message.find("HD.MMA") != std::string::npos);
    CHECK(data.pictureFiles().size() == 2 && data.filmFiles().empty() && data.soundFiles().empty());
    CHECK(data.entry("theDigSiteScene") == 0 && data.entry("2") == 2 && data.entry("none") == -1);
    const image::Image *charcoal = data.picture({1504, 10000});
    CHECK(charcoal && charcoal->w == 1);
    Error why;
    CHECK(!data.picture({1, 7}, &why) && why.message == "No pictures file 7");
    SceneStill still;
    image::Image drawn;
    CHECK(!readSceneStill(data.scripts(), 0, still) && !data.drawScene(still.background, still.pieces, drawn));
    CHECK(drawn.w == 640 && drawn.pixel(393, 164)[0] == 67 && drawn.pixel(0, 0)[0] == 42);

    Surface screen;
    screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
    std::vector<std::unique_ptr<Page>> pages = makePages(screen, data, nullptr);
    CHECK(pages.size() == 5);
    if (pages.size() != 5)
        return;
    const char *names[] = {"Scenes", "Films", "Pictures", "Sounds", "Scripts"};
    const size_t counts[] = {1, 0, 1505 + 68, 0, data.scripts().entries().size()};
    for (size_t i = 0; i < 5; ++i)
        CHECK(std::string(pages[i]->name()) == names[i] && pages[i]->count() == counts[i]);

    // The scene, with the sequence named most like it; the charcoal goes
    // once it runs, its line taking no time without the sounds.
    Page &scenes = *pages[0];
    scenes.activate(0);
    CHECK(scenes.title() == "Jinx at the Sphinx scenes: theDigSiteScene, theDigSiteSequencePickUpCharcoal");
    CHECK(pixelIs(screen, 581, 335, hdColour(1504)) && pixelIs(screen, 0, 0, cdColour(42)));
    scenes.handleKey(key::kReturn, 0);
    for (uint64_t t = 10; t <= 200; t += 10)
        scenes.update(t);
    CHECK(pixelIs(screen, 581, 335, cdColour(42)));

    // The hard disk's pictures first, in the middle of the screen: one pixel at (319, 239).
    Page &pics = *pages[2];
    pics.activate(0);
    CHECK(pixelIs(screen, 319, 239, hdColour(0)));
    pics.handleKey(key::kRight, 0);
    CHECK(pixelIs(screen, 319, 239, hdColour(1)) && pics.title() == "Jinx at the Sphinx pictures: HD.MMP P1");
    pics.handleKey(key::kDown, 0);
    CHECK(pics.title() == "Jinx at the Sphinx pictures: cd/Mummy.MMP P0");

    Page &scripts = *pages[4];
    scripts.activate(0);
    scripts.handleKey(key::kDown, 0);
    scripts.handleKey(key::kReturn, 0);
    CHECK(scripts.title() == "Jinx at the Sphinx scripts: Daphne_A");

    CHECK(findViewer("scoobydoo") != nullptr);
}

// The board, the diary and the map, cut down: two suspects' posters, the
// jar, the first clue slot and the treasure's post; two clues, both with
// the same text; a book of two spreads, each with its line; and the five
// maps.
std::vector<uint8_t> screens() {
    const std::vector<std::pair<std::string, uint16_t>> classes = {{"SuspectsAndCluesScene", 32},
                                                                   {"ThreeStateButton", 26},
                                                                   {"Sound", 4},
                                                                   {"SuspectInformation", 12},
                                                                   {"SuspectList", 10},
                                                                   {"Picture", 10},
                                                                   {"ClueInformation", 32},
                                                                   {"ClueList", 10},
                                                                   {"DiaryScene", 16},
                                                                   {"AnimationInstance", 10},
                                                                   {"Animation", 10},
                                                                   {"PageSetList", 10},
                                                                   {"MapScene", 24}};
    const auto button = [](uint32_t id, uint32_t depth, uint32_t x, uint32_t y, uint32_t picture, uint32_t file,
                           uint32_t cursor) {
        const uint32_t hover = picture == 65535 ? 65535 : picture + 1;
        return fields({{32, id},
                       {16, depth},
                       {16, x},
                       {16, y},
                       {16, picture},
                       {16, file},
                       {16, hover},
                       {16, file},
                       {16, hover},
                       {16, file},
                       {32, cursor}});
    };
    const auto join = [](std::initializer_list<std::vector<uint8_t>> parts) {
        std::vector<uint8_t> out;
        for (const std::vector<uint8_t> &p : parts)
            out.insert(out.end(), p.begin(), p.end());
        return out;
    };
    const auto listing = [&](std::initializer_list<uint32_t> entries) {
        std::vector<uint8_t> out;
        for (const uint32_t e : entries)
            out = join({out, fields({{16, 0}, {32, ref(e)}, {16, 0}, {16, 0}})});
        return out;
    };
    const auto clue = [](uint32_t id, uint32_t suspect, uint32_t picture, uint32_t line) {
        return fields({{32, id},
                       {32, suspect},
                       {16, picture},
                       {16, 0},
                       {16, picture},
                       {16, 0},
                       {16, picture},
                       {16, 0},
                       {32, ref(7)},
                       {16, line},
                       {16, 0},
                       {32, 0}});
    };
    const auto map = [](uint32_t picture) { return fields({{16, picture}, {16, 0}, {16, 104}, {16, 81}, {16, 201}}); };
    Entry book = animation("TDdiary", {{0},
                                       {1, 1},
                                       {2, 1},
                                       {3},
                                       {5, 3, 100},
                                       {6, 0, 1, 47, 39},
                                       {7, 1998, 0},
                                       {5, 0, 100},
                                       {9, 1134, 0},
                                       {5, 0, 65535},
                                       {10, 0},
                                       {5, 4, 100},
                                       {6, 0, 1, 47, 39},
                                       {7, 2006, 0},
                                       {5, 0, 100},
                                       {9, 1135, 0},
                                       {5, 0, 65535},
                                       {10, 0},
                                       {5, 32767, 65535}});
    book.cls = 10;
    const std::vector<Entry> entries = {
        {"theSuspectsAndCluesScene", 0, 1,
         fields({{16, 39},
                 {16, 0},
                 {16, 1144},
                 {16, 0},
                 {16, 676},
                 {16, 0},
                 {16, 165},
                 {16, 0},
                 {32, ref(1)},
                 {32, ref(2)},
                 {32, ref(3)},
                 {32, 30000}})},
        {"theSuspectAndCluesButtons", 1, 5,
         join({button(0, 301, 587, 422, 1453, 10000, 152), button(1, 201, 135, 23, 1316, 0, 159),
               button(2, 201, 9, 23, 1318, 0, 159), button(6, 201, 1, 147, 65535, 65535, 159),
               button(11, 201, 492, 109, 65535, 65535, 159)})},
        {"theSuspectAndCluesRegularTimeouts", 2, 1, fields({{16, 675}, {16, 0}})},
        {"theSuspectAndCluesFinalTimeouts", 2, 2, fields({{16, 166}, {16, 0}, {16, 167}, {16, 0}})},
        {"helmutSuspect", 3, 1, fields({{32, 0}, {32, 1}, {16, 160}, {16, 0}})},
        {"starrySuspect", 3, 1, fields({{32, 1}, {32, 2}, {16, 158}, {16, 0}})},
        {"theSuspects", 4, 2, listing({4, 5})},
        {"alienKeyChainText", 5, 1, fields({{16, 1243}, {16, 0}, {16, 121}, {16, 413}, {16, 201}})},
        {"nasaPatchClue", 6, 1, clue(16, 1, 1300, 228)},
        {"finalTreasureClue", 6, 1, clue(8, 5, 1301, 229)},
        {"theClues", 7, 2, listing({8, 9})},
        {"theDiaryScene", 8, 1, fields({{32, 0xffffffffu}, {32, ref(12)}, {32, ref(13)}, {32, ref(15)}})},
        {"theDiaryButtons", 1, 2, join({button(0, 0, 0, 0, 65535, 65535, 154), button(1, 301, 538, 58, 1989, 0, 159)})},
        {"theDiaryAnimation", 9, 1, fields({{32, ref(14)}, {16, 0}, {16, 0}, {16, 201}})},
        book,
        {"theDiaryPages", 11, 2,
         join({fields({{16, 0}, {16, 3}, {32, 0}, {16, 0}}), fields({{16, 0}, {16, 4}, {32, 0}, {16, 0}})})},
        {"theMapScene", 12, 1,
         fields({{32, ref(17)}, {32, ref(18)}, {32, ref(19)}, {32, ref(20)}, {32, ref(21)}, {32, ref(22)}})},
        {"firstLargeMapPicture", 5, 1, map(96)},
        {"secondLargeMapPicture", 5, 1, map(98)},
        {"thirdLargeMapPicture", 5, 1, map(95)},
        {"fourthLargeMapPicture", 5, 1, map(97)},
        {"fifthLargeMapPicture", 5, 1, map(99)},
        {"theMapButtons", 1, 1, button(0, 0, 0, 0, 65535, 65535, 154)},
    };
    return makeScripts(classes, entries);
}

bool shows(const ScreenPlayer &screen, uint16_t picture, int x, int y) {
    for (const ScenePiece &p : screen.pieces())
        if (p.picture.index == picture && p.x == x && p.y == y)
            return true;
    return false;
}

void testBoard(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", screens()));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    SuspectsAndClues read;
    CHECK(!readSuspectsAndClues(file, read));
    CHECK(read.background.index == 39 && read.enterLine->index == 676 && read.finaleLine->index == 165);
    CHECK(read.buttons.size() == 5 && read.buttons[0].normal->index == 1453 && read.buttons[0].hover->index == 1454);
    CHECK(read.buttons[0].normal->file == 10000 && read.buttons[0].cursor == 152 && !read.buttons[3].normal);
    CHECK(read.idleLines.size() == 1 && read.finalIdleLines.size() == 2 && read.idleEvery == 30000);
    CHECK(read.suspects.size() == 2 && read.suspects[1].number == 1 && read.suspects[1].button == 2);
    CHECK(read.clues.size() == 2 && read.clues[0].id == 16 && read.clues[0].line->index == 228);
    CHECK(read.clues[0].text.picture.index == 1243 && read.clues[0].text.x == 121 && read.clues[0].text.depth == 201);

    // Starry met, the patch found in the first slot, not yet looked at;
    // each line lasts a second.
    ScenePlayer game;
    game.setFlag(74, true);
    game.setFlag(67, true);
    game.setFlag(66, true);
    game.setVariable(9, 16);
    game.setVariable(14, 8);
    const ScreenPlayer::LineInfo second = [](const ResourceRef &) { return ScenePlayer::LineSound{1000, {}}; };
    BoardPlayer board;
    CHECK(!board.open(file, game, 21, second));
    CHECK(!board.finale() && !game.flag(66) && board.background()->index == 39);
    CHECK(shows(board, 1318, 9, 23) && !shows(board, 1316, 135, 23)); // Helmut not met
    CHECK(shows(board, 1300, 1, 147) && !shows(board, 1301, 492, 109) && shows(board, 1453, 587, 422));
    std::vector<ResourceRef> lines = board.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 676);
    // The patch is said once the line ends.
    board.advance(999);
    CHECK(board.takeLines().empty());
    board.advance(1);
    lines = board.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 228);

    image::Image square;
    square.w = square.h = 10;
    square.rgba.assign(10 * 10 * 4, 255);
    const ScreenPlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    // Over the patch, its text is on the scroll, and the paw shows.
    board.moveTo(3, 150, pictureOf);
    CHECK(shows(board, 1243, 121, 413) && board.cursorAt(3, 150, pictureOf) == kPawCursor);
    board.moveTo(300, 300, pictureOf);
    CHECK(!shows(board, 1243, 121, 413) && board.cursorAt(300, 300, pictureOf) == kArrowCursor);
    board.moveTo(590, 425, pictureOf);
    CHECK(shows(board, 1454, 587, 422));
    // A poster says the suspect's line; 30 seconds of nothing, the idle line.
    board.clickAt(12, 25, pictureOf);
    lines = board.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 158);
    board.advance(29999);
    CHECK(board.takeLines().empty());
    board.advance(1);
    lines = board.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 675);
    // Escape does nothing here; the jar goes back where the board came from.
    board.escape();
    CHECK(!board.leaving());
    board.clickAt(590, 425, pictureOf);
    CHECK(board.leaving() && board.leavingTo() == 21u);

    // From the boat trip, the jar goes to the dig site.
    BoardPlayer fromBoat;
    CHECK(!fromBoat.open(file, game, 27));
    fromBoat.clickAt(590, 425, pictureOf);
    CHECK(fromBoat.leavingTo() == 31u);

    // The treasure found, a poster names the culprit; the jar is gone.
    game.setFlag(72, true);
    game.setFlag(66, true);
    BoardPlayer finale;
    CHECK(!finale.open(file, game, 21, second));
    CHECK(finale.finale() && !shows(finale, 1453, 587, 422) && shows(finale, 1301, 492, 109) && !game.flag(66));
    lines = finale.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 165);
    finale.advance(1000);
    CHECK(finale.takeLines().empty()); // the new clue isn't said at the finale
    finale.advance(30000);
    finale.advance(30000);
    lines = finale.takeLines();
    CHECK(lines.size() == 2 && lines[0].index == 166 && lines[1].index == 167);
    finale.clickAt(12, 25, pictureOf);
    CHECK(finale.leavingTo() == 6u && game.variable(8) == 1);
    const std::vector<SaveRequest> saves = finale.takeSaves();
    CHECK(saves.size() == 1 && saves[0].what == SaveRequest::kDelete);
}

void testDiaryAndMap(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", screens()));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    Diary read;
    CHECK(!readDiary(file, read));
    CHECK(read.buttons.size() == 2 && read.depth == 201 && read.pages == std::vector<uint16_t>({3, 4}));

    image::Image square;
    square.w = square.h = 10;
    square.rgba.assign(10 * 10 * 4, 255);
    const ScreenPlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    DiaryPlayer diary;
    CHECK(!diary.open(file, 21));
    CHECK(!diary.background() && shows(diary, 1998, 47, 39) && shows(diary, 1989, 538, 58));
    diary.advance(100);
    std::vector<ResourceRef> lines = diary.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 1134 && !diary.takeSilence());
    // The edge turns the page; the book takes a click and does nothing.
    CHECK(diary.cursorAt(540, 60, pictureOf) == kPawCursor && diary.cursorAt(50, 40, pictureOf) == kArrowCursor);
    diary.clickAt(50, 40, pictureOf);
    CHECK(!diary.leaving());
    diary.clickAt(540, 60, pictureOf);
    CHECK(diary.page() == 1 && shows(diary, 2006, 47, 39) && diary.takeSilence() && !diary.takeSilence());
    diary.advance(100);
    lines = diary.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 1135);
    // After the last, the first; off the book, back.
    diary.clickAt(540, 60, pictureOf);
    CHECK(diary.page() == 0);
    CHECK(diary.cursorAt(10, 300, pictureOf) == 154);
    diary.clickAt(10, 300, pictureOf);
    CHECK(diary.leaving() && diary.leavingTo() == 21u);

    ScenePlayer game;
    game.setVariable(15, 2);
    MapPlayer map;
    CHECK(!map.open(file, game, 31));
    CHECK(shows(map, 95, 104, 81));
    map.clickAt(110, 90, pictureOf); // the map takes it, and nothing happens
    CHECK(!map.leaving());
    map.clickAt(10, 10, pictureOf);
    CHECK(map.leaving() && map.leavingTo() == 31u);
    DiaryPlayer escaped;
    CHECK(!escaped.open(file, 21));
    escaped.escape();
    CHECK(escaped.leaving() && escaped.leavingTo() == 21u);
    game.setVariable(15, 5);
    MapPlayer none;
    CHECK(!none.open(file, game, 31) && none.pieces().empty());
}

// The Sphinx's door, cut down to one level of three groups, two of them
// on the stone: the wall's places at x 100 and 200, the stone's at 50 and
// 70 past 300,400. Its leave button is 6, in the corner.
std::vector<uint8_t> doorPuzzle() {
    const std::vector<std::pair<std::string, uint16_t>> classes = {{"MummyApplication", 4},
                                                                   {"SphinxDoorPuzzleScene", 36},
                                                                   {"ActivityScene", 10},
                                                                   {"ThreeStateButton", 26},
                                                                   {"SphinxDoorPuzzleLevel", 12},
                                                                   {"SphinxDoorPuzzleHieroglyphList", 4},
                                                                   {"SphinxDoorPuzzleHieroglyph", 20},
                                                                   {"Location", 4},
                                                                   {"SphinxDoorPuzzleRosettaStone", 16},
                                                                   {"Offset", 4}};
    const auto glyph = [](uint32_t number, uint32_t first) {
        return fields({{32, number},
                       {16, first},
                       {16, 0},
                       {16, first + 1},
                       {16, 0},
                       {16, first + 2},
                       {16, 0},
                       {16, first + 3},
                       {16, 0}});
    };
    const auto activity = [](uint16_t kind, uint32_t value) {
        return fields({{16, kind}, {32, value}, {16, 0}, {16, 0}});
    };
    std::vector<uint8_t> scene = activity(1, 37);
    for (const std::vector<uint8_t> &r : {activity(2, 1153), activity(0, ref(3)), activity(3, 33)})
        scene.insert(scene.end(), r.begin(), r.end());
    std::vector<uint8_t> glyphs;
    for (const uint32_t e : {6u, 7u, 8u})
        for (const uint8_t b : fields({{32, ref(e)}}))
            glyphs.push_back(b);
    const std::vector<Entry> entries = {
        {"theMummyApplication", 0, 1, fields({{32, 0}})},
        {"theSphinxDoorPuzzleScene", 1, 1,
         fields({{32, ref(2)},
                 {32, ref(4)},
                 {32, 1272},
                 {32, 1271},
                 {32, 1273},
                 {32, 988},
                 {32, 989},
                 {32, 1005},
                 {32, 0xffffffffu}})},
        {"sdpActivityScene", 2, 4, scene},
        {"sdpButtons", 3, 1,
         fields({{32, 6},
                 {16, 201},
                 {16, 587},
                 {16, 4},
                 {16, 1454},
                 {16, 10000},
                 {16, 1453},
                 {16, 10000},
                 {16, 1453},
                 {16, 10000},
                 {32, 157}})},
        {"sdpLevels", 4, 1, fields({{32, ref(5)}, {32, ref(9)}, {32, ref(10)}})},
        {"sdpHieroglyphs", 5, 3, glyphs},
        {"sdpHieroglyph1", 6, 1, glyph(1, 100)},
        {"sdpHieroglyph2", 6, 1, glyph(2, 110)},
        {"sdpHieroglyph3", 6, 1, glyph(3, 120)},
        {"sdpHieroglyphLocations", 7, 2, fields({{16, 100}, {16, 50}, {16, 200}, {16, 50}})},
        {"sdpRosettaStone", 8, 1, fields({{32, 2}, {32, ref(11)}, {32, 0}, {16, 300}, {16, 400}})},
        {"sdpOffsets", 9, 2, fields({{16, 50}, {16, 0}, {16, 70}, {16, 0}})},
    };
    return makeScripts(classes, entries);
}

void testDoorPuzzle(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", doorPuzzle()));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    DoorPuzzle read;
    CHECK(!readDoorPuzzle(file, 0, read));
    CHECK(read.activity.background.index == 37 && read.activity.music->index == 1153 && read.activity.backTo == 33);
    CHECK(read.activity.buttons.size() == 1 && read.activity.buttons[0].id == 6);
    CHECK(read.hieroglyphs.size() == 3 && read.hieroglyphs[2].number == 3 && read.hieroglyphs[2].onStone.index == 123);
    CHECK(read.places.size() == 2 && read.places[1].x == 200 && read.stoneShows == 2 && read.stone.y == 400);
    CHECK(read.right->index == 1272 && read.wrongLines.size() == 1 && read.wrongLines[0].index == 1005);
    CHECK(bool(readDoorPuzzle(file, 1, read)));

    image::Image square;
    square.w = square.h = 10;
    square.rgba.assign(10 * 10 * 4, 255);
    const ScreenPlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    const ScreenPlayer::LineInfo second = [](const ResourceRef &) { return ScenePlayer::LineSound{1000, {}}; };
    // The first visit draws two of the three and keeps them; the stone, taken by the sequence in, is given back.
    ScenePlayer game;
    DoorPuzzlePlayer door;
    CHECK(!door.open(file, game, true, second, 1));
    CHECK(game.hieroglyphs() == door.order() && door.order().size() == 2);
    CHECK(game.hasItem(11));
    CHECK(door.background()->index == 37 && door.setsMusic() && door.music()->index == 1153);
    const uint32_t first = door.order()[0];
    CHECK(shows(door, uint16_t(100 + 10 * first + 3), 350, 400));
    // Fred's line, then Velma's; till then a press does nothing.
    std::vector<ResourceRef> lines = door.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 988);
    const size_t right = door.atPlace(0) == first ? 0 : 1;
    const int rightX = right == 0 ? 105 : 205;
    door.clickAt(rightX, 55, pictureOf);
    CHECK(door.pressed() == 0 && !door.playing());
    door.advance(1000);
    lines = door.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 989);
    door.advance(1000);
    CHECK(door.playing());
    // Coming over a group plays its sound; the wrong one lets all go.
    const int otherX = right == 0 ? 205 : 105;
    door.moveTo(rightX, 55, pictureOf);
    std::vector<ResourceRef> sounds = door.takeSounds();
    CHECK(sounds.size() == 1 && sounds[0].index == 1273);
    // Held, a group shows its held picture; let go, it is under the
    // pointer again.
    door.pressAt(otherX, 55, pictureOf);
    CHECK(shows(door, uint16_t(100 + 10 * door.atPlace(1 - right) + 1), otherX - 5, 50));
    door.releaseAt(otherX, 55, pictureOf);
    CHECK(door.pressed() == 0 && shows(door, uint16_t(100 + 10 * door.atPlace(1 - right) + 2), otherX - 5, 50));
    sounds = door.takeSounds();
    CHECK(sounds.size() == 2 && sounds[0].index == 1273 && sounds[1].index == 1271);
    lines = door.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 1005);
    // A right one stays down, taking no more clicks; in order, the door
    // opens and the stone is taken.
    door.clickAt(rightX, 55, pictureOf);
    CHECK(door.pressed() == 1 && shows(door, uint16_t(100 + 10 * first + 1), rightX - 5, 50));
    CHECK(door.takeSounds().size() == 2);
    // Let go off the group, a press on it is no click.
    door.pressAt(otherX, 55, pictureOf);
    door.moveTo(0, 0, pictureOf);
    door.releaseAt(otherX + 40, 55, pictureOf);
    CHECK(door.pressed() == 1);
    door.pressAt(otherX, 55, pictureOf);
    door.moveTo(otherX + 40, 55, pictureOf);
    door.moveTo(otherX, 55, pictureOf);
    door.releaseAt(otherX, 55, pictureOf);
    CHECK(door.pressed() == 1);
    // A group down is no button, and plays nothing coming over it.
    (void)door.takeSounds();
    door.clickAt(rightX, 55, pictureOf);
    CHECK(door.pressed() == 1 && door.takeSounds().empty());
    door.clickAt(otherX, 55, pictureOf);
    CHECK(door.leaving() && door.leavingTo() == 33u && game.flag(63) && !game.hasItem(11));

    // The groups kept come back, in the wall's new order; 6 leaves.
    DoorPuzzlePlayer again;
    CHECK(!again.open(file, game, false, second, 2));
    CHECK(again.order() == game.hieroglyphs());
    again.clickAt(590, 8, pictureOf);
    CHECK(again.leaving() && again.leavingTo() == 33u && game.hasItem(11));
}

// The bottle game, cut down to two bottles, 0 at x 10 and 1 at 110, each
// showing only when struck; the tune strikes 1 then 0. Its jar is
// button 7.
std::vector<uint8_t> bottleGame() {
    const std::vector<std::pair<std::string, uint16_t>> classes = {
        {"MummyApplication", 4},        {"PizzeriaFountainScene", 28},   {"ActivityScene", 10},
        {"ThreeStateButton", 26},       {"PizzeriaFountainLevel", 12},   {"PizzeriaFountainBottleList", 4},
        {"PizzeriaFountainBottle", 12}, {"PizzeriaFountainSequence", 4}, {"Animation", 10}};
    const auto activity = [](uint16_t kind, uint32_t value) {
        return fields({{16, kind}, {32, value}, {16, 0}, {16, 0}});
    };
    std::vector<uint8_t> scene = activity(1, 34);
    for (const std::vector<uint8_t> &r : {activity(2, 0xffffffffu), activity(0, ref(3)), activity(3, 24)})
        scene.insert(scene.end(), r.begin(), r.end());
    const auto bottle = [](uint16_t number) {
        Entry e = animation("PSFbottle0" + std::to_string(number + 1), {{0},
                                                                        {1, 1},
                                                                        {2},
                                                                        {3},
                                                                        {5, 1, 65535},
                                                                        {6, 0, 65535},
                                                                        {5, 137, 100},
                                                                        {6, 0, 1, uint16_t(10 + 100 * number), 50},
                                                                        {7, uint16_t(900 + number), 0},
                                                                        {5, 32767, 65535},
                                                                        {6, 0, 65535}});
        e.cls = 8;
        return e;
    };
    const std::vector<Entry> entries = {
        {"theMummyApplication", 0, 1, fields({{32, 0}})},
        {"thePizzeriaFountainScene", 1, 1,
         fields({{32, ref(2)}, {32, ref(4)}, {32, 9}, {32, 11}, {32, 10}, {32, 636}, {32, 637}})},
        {"pfActivityScene", 2, 4, scene},
        {"thePizzeriaFountainButtons", 3, 1,
         fields({{32, 7},
                 {16, 201},
                 {16, 587},
                 {16, 4},
                 {16, 1454},
                 {16, 10000},
                 {16, 1453},
                 {16, 10000},
                 {16, 1453},
                 {16, 10000},
                 {32, 157}})},
        {"pfLevels", 4, 1, fields({{32, ref(5)}, {32, ref(8)}, {32, 1225}})},
        {"pfBottles", 5, 2, fields({{32, ref(6)}, {32, ref(7)}})},
        {"pfBottle01", 6, 1, fields({{32, 0}, {32, ref(9)}, {32, 1217}})},
        {"pfBottle02", 6, 1, fields({{32, 1}, {32, ref(10)}, {32, 1218}})},
        {"pfSequence", 7, 2, fields({{32, 1}, {32, 0}})},
        bottle(0),
        bottle(1),
    };
    return makeScripts(classes, entries);
}

bool heard(std::vector<ResourceRef> sounds, uint16_t index) {
    return sounds.size() == 1 && sounds[0].index == index;
}

void testBottleGame(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", bottleGame()));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    BottleGame read;
    CHECK(!readBottleGame(file, 0, read));
    CHECK(read.activity.background.index == 34 && !read.activity.music && read.activity.backTo == 24);
    CHECK(read.bottles.size() == 2 && read.bottles[1].number == 1 && read.bottles[1].animation == 10);
    CHECK(read.bottles[1].note->index == 1218 && read.tune == std::vector<uint32_t>({1, 0}));
    CHECK(read.song->index == 1225 && read.firstLine->index == 9 && read.leaveLines.size() == 2);
    CHECK(bool(readBottleGame(file, 1, read)));

    image::Image square;
    square.w = square.h = 10;
    square.rgba.assign(10 * 10 * 4, 255);
    const ScreenPlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    const ScreenPlayer::LineInfo second = [](const ResourceRef &) { return ScenePlayer::LineSound{1000, {}}; };
    // The first visit's line, then the song, then the tune struck, each
    // once the one before has ended; the pointer hidden till then.
    ScenePlayer game;
    BottleGamePlayer bottles;
    CHECK(!bottles.open(file, game, true, second, 1));
    CHECK(bottles.setsMusic() && !bottles.music() && bottles.background()->index == 34);
    CHECK(heard(bottles.takeLines(), 9) && bottles.cursorAt(15, 55, pictureOf) == kNoCursor);
    CHECK(bottles.pieces().size() == 1); // only the jar: the bottles are the background's
    bottles.advance(1000);
    CHECK(heard(bottles.takeLines(), 1225) && bottles.takeSounds().empty());
    bottles.advance(1000);
    CHECK(heard(bottles.takeSounds(), 1218) && shows(bottles, 901, 110, 50));
    bottles.advance(999);
    CHECK(bottles.takeSounds().empty());
    bottles.advance(1);
    CHECK(heard(bottles.takeSounds(), 1217) && !bottles.playing());
    bottles.advance(1000);
    CHECK(bottles.playing() && bottles.cursorAt(15, 55, pictureOf) == 102);

    // The wrong bottle: it rings, the line for it, and the tune again.
    bottles.clickAt(15, 55, pictureOf);
    CHECK(heard(bottles.takeSounds(), 1217) && !bottles.playing());
    bottles.advance(1000);
    CHECK(heard(bottles.takeLines(), 11));
    bottles.advance(1000);
    CHECK(heard(bottles.takeSounds(), 1218));
    bottles.advance(2000);
    CHECK(bottles.playing());
    // The tune played back: variable 21, the line for it, and back.
    bottles.clickAt(115, 55, pictureOf);
    bottles.clickAt(15, 55, pictureOf);
    CHECK(bottles.struck() == 2 && game.variable(21) == 1 && bottles.takeSounds().size() == 3);
    bottles.advance(1000);
    CHECK(heard(bottles.takeLines(), 10) && !bottles.leaving());
    bottles.advance(1000);
    CHECK(bottles.leaving() && bottles.leavingTo() == 24u);

    // Seen before, it starts with the song; the jar says a line and goes.
    BottleGamePlayer again;
    CHECK(!again.open(file, game, false, second, 2));
    CHECK(heard(again.takeLines(), 1225));
    again.clickAt(590, 8, pictureOf);
    const std::vector<ResourceRef> lines = again.takeLines();
    CHECK(lines.size() == 1 && (lines[0].index == 636 || lines[0].index == 637));
    again.advance(1000);
    CHECK(again.leaving() && again.leavingTo() == 24u);

    // Escape cuts the line and the song short, does nothing as the tune is
    // struck, and leaves once it is the player's turn.
    BottleGamePlayer escaped;
    CHECK(!escaped.open(file, game, true, second, 3));
    CHECK(heard(escaped.takeLines(), 9));
    escaped.escape();
    CHECK(escaped.takeSilence() && heard(escaped.takeLines(), 1225));
    escaped.escape();
    CHECK(escaped.takeSilence() && heard(escaped.takeSounds(), 1218));
    escaped.escape();
    CHECK(!escaped.takeSilence() && !escaped.leaving());
    escaped.advance(2000);
    CHECK(escaped.playing());
    escaped.escape();
    CHECK(escaped.leaving() && escaped.leavingTo() == 24u && escaped.takeLines().empty());
}

// The mini computer, cut down: ten landmarks, 0 to 9, ranked 9 down to
// 0, their large pictures 600 + n and small 650 + n; the arrows at 65
// and 506, Test Data at 50,328, the jar at 515,329, and eight boxes
// 20 apart from 100,400.
std::vector<uint8_t> miniComputer() {
    const std::vector<std::pair<std::string, uint16_t>> classes = {{"MummyApplication", 4},
                                                                   {"MiniComputerGameScene", 72},
                                                                   {"ActivityScene", 10},
                                                                   {"ThreeStateButton", 26},
                                                                   {"ThreeStateButtonList", 4},
                                                                   {"MiniComputerGameLevel", 4},
                                                                   {"MiniComputerGameLandmarkList", 4},
                                                                   {"MiniComputerGameLandmark", 16},
                                                                   {"MiniComputerGameSlot", 8},
                                                                   {"Sound", 4}};
    const auto activity = [](uint16_t kind, uint32_t value) {
        return fields({{16, kind}, {32, value}, {16, 0}, {16, 0}});
    };
    const auto button = [](uint32_t id, uint32_t x, uint32_t y, uint32_t picture) {
        return fields({{32, id},
                       {16, 201},
                       {16, x},
                       {16, y},
                       {16, picture},
                       {16, 0},
                       {16, picture + 2},
                       {16, 0},
                       {16, picture + 1},
                       {16, 0},
                       {32, 159}});
    };
    std::vector<uint8_t> scene = activity(0, ref(3));
    for (const std::vector<uint8_t> &r : {activity(1, 22), activity(2, 1153), activity(3, 33)})
        scene.insert(scene.end(), r.begin(), r.end());
    std::vector<uint8_t> list;
    std::vector<uint8_t> boxes;
    for (uint32_t n = 0; n < 10; ++n) {
        const std::vector<uint8_t> r = fields({{32, ref(12 + n)}});
        list.insert(list.end(), r.begin(), r.end());
    }
    for (uint32_t b = 0; b < 8; ++b) {
        const std::vector<uint8_t> r = fields({{16, 100 + 20 * b}, {16, 400}, {16, 100 + 20 * b}, {16, 400}});
        boxes.insert(boxes.end(), r.begin(), r.end());
    }
    std::vector<Entry> entries = {
        {"theMummyApplication", 0, 1, fields({{32, 0}})},
        {"theMiniComputerGameScene", 1, 1,
         fields({{32, ref(2)},
                 {16, 316},
                 {16, 220},
                 {32, ref(10)},
                 {32, ref(7)},
                 {32, ref(9)},
                 {32, 615},
                 {32, 22},
                 {32, 31},
                 {32, 32},
                 {32, 34},
                 {32, ref(8)},
                 {32, 36},
                 {32, 1198},
                 {32, 1199},
                 {32, 1197},
                 {32, 1201},
                 {32, 1202},
                 {32, 1200}})},
        {"mcActivityScene", 2, 4, scene},
        {"mcButtons", 3, 1, button(12, 515, 329, 679)},
        {"mcLeftArrow", 3, 1, button(9, 65, 215, 616)},
        {"mcRightArrow", 3, 1, button(10, 506, 214, 682)},
        {"mcTestData", 3, 1, button(11, 50, 328, 685)},
        {"mcGameButtons", 4, 3, fields({{32, ref(4)}, {32, ref(5)}, {32, ref(6)}})},
        {"mcIncorrectSounds", 9, 2, fields({{32, 33}, {32, 35}})},
        {"mcSlots", 8, 8, boxes},
        {"mcLevels", 5, 1, fields({{32, ref(11)}})},
        {"mcSpookyLandmarks", 6, 10, list},
    };
    for (uint32_t n = 0; n < 10; ++n)
        entries.push_back({"mcLandmark" + std::to_string(n), 7, 1,
                           fields({{32, 600 + n}, {32, 650 + n}, {32, 108 + n}, {32, 9 - n}})});
    return makeScripts(classes, entries);
}

void testMiniComputer(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", miniComputer()));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    MiniComputer read;
    CHECK(!readMiniComputer(file, 0, read));
    CHECK(read.activity.background.index == 22 && read.activity.backTo == 33 && read.centre.x == 316);
    CHECK(read.landmarks.size() == 10 && read.landmarks[2].small.index == 652 && read.landmarks[2].rank == 7);
    CHECK(read.gameButtons.size() == 3 && read.gameButtons[2].id == 11 && read.boxes.size() == 8);
    CHECK(read.wrongLines.size() == 2 && read.idleLines.size() == 2 && read.quit->index == 1200);

    image::Image square;
    square.w = square.h = 10;
    square.rgba.assign(10 * 10 * 4, 255);
    const ScreenPlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    const ScreenPlayer::LineInfo second = [](const ResourceRef &) { return ScenePlayer::LineSound{1000, {}}; };
    // The first visit's line, with the pointer hidden and clicks taken by nothing.
    ScenePlayer game;
    MiniComputerPlayer computer;
    CHECK(!computer.open(file, game, true, pictureOf, second, 3));
    CHECK(heard(computer.takeLines(), 31) && !computer.playing());
    CHECK(computer.cursorAt(316, 220, pictureOf) == kNoCursor);
    computer.clickAt(520, 335, pictureOf);
    CHECK(!computer.leaving());
    computer.advance(1000);
    CHECK(computer.playing() && computer.landmarks().size() == 8);
    // Eight different, ranked 0 to 7 by their records' ranks, the first shown.
    std::vector<uint32_t> ranks;
    for (size_t i = 0; i < 8; ++i)
        ranks.push_back(computer.rankOf(i));
    std::sort(ranks.begin(), ranks.end());
    CHECK(ranks == std::vector<uint32_t>({0, 1, 2, 3, 4, 5, 6, 7}));
    CHECK(computer.shown() == 0 && shows(computer, uint16_t(600 + computer.landmarks()[0]), 311, 215));

    // The landmark shown taken, its cursor held; put in box 1.
    computer.clickAt(316, 220, pictureOf);
    CHECK(computer.cursorAt(10, 10, pictureOf) == 108 + computer.landmarks()[0]);
    computer.clickAt(125, 405, pictureOf);
    const std::vector<ResourceRef> taken = computer.takeSounds();
    CHECK(computer.boxes()[1] == 0 && taken.size() == 2 && taken[0].index == 1198 && taken[1].index == 1199);
    // The arrows page through, round from the first to the last.
    computer.clickAt(70, 220, pictureOf);
    CHECK(computer.shown() == 7);
    computer.clickAt(510, 220, pictureOf);
    CHECK(computer.shown() == 0);
    // Put in box 1 again from the screen: the one there moves out of its old box.
    computer.clickAt(316, 220, pictureOf);
    computer.clickAt(165, 405, pictureOf);
    CHECK(computer.boxes()[1] == -1 && computer.boxes()[3] == 0);
    // Another put in box 3 pushes it on to box 4.
    computer.clickAt(510, 220, pictureOf);
    computer.clickAt(316, 220, pictureOf);
    computer.clickAt(165, 405, pictureOf);
    CHECK(computer.boxes()[3] == 1 && computer.boxes()[4] == 0);

    // Each in its own box but the first and last swapped: the test locks
    // those right and empties the rest.
    MiniComputerPlayer tested;
    CHECK(!tested.open(file, game, false, pictureOf, second, 3));
    for (size_t box = 0; box < 8; ++box) {
        size_t want = 0;
        for (size_t i = 0; i < 8; ++i)
            if (tested.rankOf(i) == box)
                want = i;
        while (tested.shown() != want)
            tested.clickAt(510, 220, pictureOf);
        tested.clickAt(316, 220, pictureOf);
        tested.clickAt(int(105 + 20 * (box == 0 ? 7 : box == 7 ? 0 : box)), 405, pictureOf);
    }
    tested.clickAt(55, 333, pictureOf);
    CHECK(tested.boxes()[0] == -1 && tested.boxes()[7] == -1 && tested.boxes()[1] >= 0);
    const std::vector<ResourceRef> wrong = tested.takeLines();
    CHECK(wrong.size() == 1 && (wrong[0].index == 33 || wrong[0].index == 35));
    // A box locked takes no click; the two left put right, it is solved.
    const int locked = tested.boxes()[1];
    tested.clickAt(125, 405, pictureOf);
    CHECK(tested.boxes()[1] == locked && tested.playing());
    for (size_t box : {0, 7}) {
        size_t want = 0;
        for (size_t i = 0; i < 8; ++i)
            if (tested.rankOf(i) == box)
                want = i;
        while (tested.shown() != want)
            tested.clickAt(510, 220, pictureOf);
        tested.clickAt(316, 220, pictureOf);
        tested.clickAt(int(105 + 20 * box), 405, pictureOf);
    }
    tested.clickAt(55, 333, pictureOf);
    CHECK(!tested.playing() && game.variable(22) == 1 && heard(tested.takeLines(), 36));
    tested.advance(1000);
    CHECK(tested.leaving() && tested.leavingTo() == 33u);

    // Later visits start in play; an idle line after 33 seconds; the jar plays its sound and goes.
    MiniComputerPlayer again;
    CHECK(!again.open(file, game, false, pictureOf, second, 4));
    CHECK(again.playing() && again.takeLines().empty());
    again.advance(32999);
    CHECK(again.takeLines().empty());
    again.advance(1);
    const std::vector<ResourceRef> idle = again.takeLines();
    CHECK(idle.size() == 1 && (idle[0].index == 32 || idle[0].index == 34));
    again.clickAt(520, 335, pictureOf);
    CHECK(heard(again.takeLines(), 1200) && !again.leaving());
    again.advance(1000);
    CHECK(again.leaving() && again.leavingTo() == 33u);
    // Escape in play leaves at once.
    MiniComputerPlayer escaped;
    CHECK(!escaped.open(file, game, false, pictureOf, second, 5));
    escaped.escape();
    CHECK(escaped.leaving() && escaped.leavingTo() == 33u);
}

// The rug game, cut down: two pairs of rugs, 0 and 1, at four places
// 100 apart from 100,100; each hangs as picture 700, turns over to 701
// or 702 and back, and goes to its pile as 711 or 712, cueing 5 as it
// lands. The ropes are picture 690 at 0,0; the jar is at 587,4.
std::vector<uint8_t> rugGame() {
    const std::vector<std::pair<std::string, uint16_t>> classes = {
        {"MummyApplication", 4},    {"RugBoothGameScene", 12}, {"ActivityScene", 10},
        {"ThreeStateButton", 26},   {"RugBoothGameStack", 8},  {"RugBoothGameLevel", 16},
        {"RugBoothGameRugList", 4}, {"RugBoothGameRug", 8},    {"Offset", 4},
        {"Animation", 10}};
    const auto activity = [](uint16_t kind, uint32_t value) {
        return fields({{16, kind}, {32, value}, {16, 0}, {16, 0}});
    };
    std::vector<uint8_t> scene = activity(1, 46);
    for (const std::vector<uint8_t> &r : {activity(2, 1139), activity(0, ref(3)), activity(3, 22)})
        scene.insert(scene.end(), r.begin(), r.end());
    const auto rug = [](uint16_t pair) {
        const uint16_t face = 701 + pair;
        Entry e = animation("RBrugsEasy_0" + std::to_string(pair + 1), {{0},
                                                                        {1, 1},
                                                                        {2},
                                                                        {3},
                                                                        {5, 2, 65535},
                                                                        {6, 0, 1, 0, 0},
                                                                        {7, 700, 0},
                                                                        {5, 152, 500},
                                                                        {6, 0, 1, 0, 0},
                                                                        {7, face, 0},
                                                                        {9, 1229, 0},
                                                                        {5, 0, 65535},
                                                                        {5, 153, 500},
                                                                        {6, 0, 1, 0, 0},
                                                                        {7, 700, 0},
                                                                        {5, 154, 500},
                                                                        {6, 0, 1, 0, 0},
                                                                        {7, uint16_t(face + 10), 0},
                                                                        {5, 0, 500},
                                                                        {10, 5},
                                                                        {5, 0, 65535},
                                                                        {5, 155, 500},
                                                                        {6, 0, 1, 0, 0},
                                                                        {7, uint16_t(face + 10), 0},
                                                                        {5, 0, 500},
                                                                        {10, 5},
                                                                        {5, 0, 65535},
                                                                        {5, 32767, 65535}});
        e.cls = 9;
        return e;
    };
    std::vector<uint8_t> places;
    for (uint32_t p = 0; p < 4; ++p) {
        const std::vector<uint8_t> r = fields({{16, 100 + 100 * (p % 2)}, {16, 100 + 100 * (p / 2)}});
        places.insert(places.end(), r.begin(), r.end());
    }
    const std::vector<Entry> entries = {
        {"theMummyApplication", 0, 1, fields({{32, 0}})},
        {"theRugBoothGameScene", 1, 1, fields({{32, ref(2)}, {32, ref(4)}, {32, ref(5)}})},
        {"rbgActivityScene", 2, 4, scene},
        {"theRugBoothGameButtons", 3, 1,
         fields({{32, 21},
                 {16, 301},
                 {16, 587},
                 {16, 4},
                 {16, 1454},
                 {16, 10000},
                 {16, 1453},
                 {16, 10000},
                 {16, 1453},
                 {16, 10000},
                 {32, 157}})},
        {"rbgStacks", 4, 2, fields({{32, 154}, {16, 0}, {16, 5}, {32, 155}, {16, 0}, {16, 5}})},
        {"rbgLevels", 5, 1, fields({{32, 690}, {16, 0}, {16, 0}, {32, ref(6)}, {32, ref(9)}})},
        {"rbgRugsEasy", 6, 2, fields({{32, ref(7)}, {32, ref(8)}})},
        {"rbgRug01", 7, 1, fields({{32, 0}, {32, ref(10)}})},
        {"rbgRug02", 7, 1, fields({{32, 1}, {32, ref(11)}})},
        {"rbgOffsetsEasy", 8, 4, places},
        rug(0),
        rug(1),
    };
    return makeScripts(classes, entries);
}

void testRugGame(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", rugGame()));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    RugGame read;
    CHECK(!readRugGame(file, 0, read));
    CHECK(read.activity.background.index == 46 && read.activity.music->index == 1139 && read.activity.backTo == 22);
    CHECK(read.piles.size() == 2 && read.piles[1].part == 155 && read.piles[1].step.y == 5);
    CHECK(read.ropes->index == 690 && read.rugs.size() == 2 && read.rugs[1].pair == 1 && read.rugs[1].animation == 11);
    CHECK(read.places.size() == 4 && read.places[3].x == 200 && read.places[3].y == 200);
    CHECK(bool(readRugGame(file, 1, read)));

    image::Image square;
    square.w = square.h = 10;
    square.rgba.assign(10 * 10 * 4, 255);
    const ScreenPlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    const ScreenPlayer::LineInfo second = [](const ResourceRef &) { return ScenePlayer::LineSound{1000, {}}; };
    const auto rugAt = [](const RugGamePlayer &rugs, uint32_t pair, size_t skip) {
        for (size_t i = 0; i < rugs.rugs(); ++i)
            if (rugs.pairOf(i) == pair && skip-- == 0)
                return i;
        return rugs.rugs();
    };
    const auto click = [&](RugGamePlayer &rugs, size_t i) {
        rugs.clickAt(rugs.placeOf(i).x + 5, rugs.placeOf(i).y + 5, pictureOf);
    };

    // Joseph's first line with the pointer hidden, then the rugs, all at
    // places of their own.
    ScenePlayer game;
    RugGamePlayer rugs;
    CHECK(!rugs.open(file, game, true, second, 3));
    CHECK(rugs.setsMusic() && rugs.music()->index == 1139 && heard(rugs.takeLines(), 663));
    CHECK(rugs.rugs() == 4 && rugs.cursorAt(105, 105, pictureOf) == kNoCursor);
    std::set<std::pair<int, int>> at;
    for (size_t i = 0; i < 4; ++i)
        at.insert({rugs.placeOf(i).x, rugs.placeOf(i).y});
    CHECK(at.size() == 4 && shows(rugs, 690, 0, 0) && shows(rugs, 700, 100, 100));
    rugs.advance(1000);
    CHECK(rugs.playing() && rugs.cursorAt(105, 105, pictureOf) == 159);

    // Two that differ turn over, then back, and take clicks again.
    const size_t a = rugAt(rugs, 0, 0);
    const size_t b = rugAt(rugs, 1, 0);
    click(rugs, a);
    click(rugs, b);
    rugs.advance(10);
    CHECK(rugs.takeSounds().size() == 2 && shows(rugs, 701, rugs.placeOf(a).x, rugs.placeOf(a).y));
    rugs.advance(600);
    CHECK(shows(rugs, 700, rugs.placeOf(a).x, rugs.placeOf(a).y) &&
          rugs.cursorAt(rugs.placeOf(a).x + 5, rugs.placeOf(a).y + 5, pictureOf) != 159);
    rugs.advance(600);
    CHECK(rugs.cursorAt(rugs.placeOf(a).x + 5, rugs.placeOf(a).y + 5, pictureOf) == 159);

    // A pair goes to the piles, one to each, the next a step further up.
    const size_t a2 = rugAt(rugs, 0, 1);
    click(rugs, a);
    click(rugs, a2);
    rugs.advance(600);
    CHECK(rugs.matched(a) && rugs.matched(a2));
    rugs.advance(600);
    CHECK(rugs.placeOf(a).x == 0 && rugs.placeOf(a).y == 0 && rugs.placeOf(a2).y == 0);
    const size_t b2 = rugAt(rugs, 1, 1);
    click(rugs, b);
    click(rugs, b2);
    rugs.advance(1200);
    CHECK(rugs.placeOf(b).y == -5 && rugs.placeOf(b2).y == -5 && shows(rugs, 712, 0, -5));
    // All matched and landed: variable 24, and back to the booth.
    CHECK(!rugs.leaving());
    rugs.advance(400);
    CHECK(rugs.leaving() && rugs.leavingTo() == 22u && game.variable(24) == 1);

    // Later visits: the other line, Escape cuts it, and Escape again leaves.
    RugGamePlayer again;
    CHECK(!again.open(file, game, false, second, 4));
    CHECK(heard(again.takeLines(), 664));
    // The cover over the screen takes the jar's click while the line plays.
    again.clickAt(590, 8, pictureOf);
    CHECK(!again.leaving());
    again.escape();
    CHECK(again.playing() && !again.leaving());
    again.escape();
    CHECK(again.leaving() && again.leavingTo() == 22u);
}

// The prize machine, cut down: the lights go round in eight bulbs of
// 100 ms, the corners cueing 1 to 4 and between them 5; a game starts
// with 300 ms of flashing, a prize flashes 200 ms and the machine
// breaks down in 300. Each prize's animation takes 500 ms. The slot is
// 128,340 to 286,402, Stop at 287,300 and the jar at 587,4.
std::vector<uint8_t> prizeMachine() {
    const std::vector<std::pair<std::string, uint16_t>> classes = {
        {"MummyApplication", 4},  {"RedemptionGameScene", 104}, {"ActivityScene", 10},
        {"ThreeStateButton", 26}, {"RedemptionGamePrize", 16},  {"Label", 4},
        {"Animation", 10}};
    const auto activity = [](uint16_t kind, uint32_t value) {
        return fields({{16, kind}, {32, value}, {16, 0}, {16, 0}});
    };
    std::vector<uint8_t> scene = activity(1, 31);
    for (const std::vector<uint8_t> &r : {activity(2, 1151), activity(0, ref(3)), activity(3, 24)})
        scene.insert(scene.end(), r.begin(), r.end());
    const auto button = [](uint32_t id, uint32_t x, uint32_t y, uint32_t picture, uint32_t cursor) {
        return fields({{32, id},
                       {16, 201},
                       {16, x},
                       {16, y},
                       {16, picture},
                       {16, 0},
                       {16, picture},
                       {16, 0},
                       {16, picture},
                       {16, 0},
                       {32, cursor}});
    };
    std::vector<uint8_t> buttons = button(2, 587, 4, 1454, 157);
    const std::vector<uint8_t> stop = button(1, 287, 300, 1134, 159);
    buttons.insert(buttons.end(), stop.begin(), stop.end());
    const auto prize = [](const std::string &name, uint32_t kind, uint32_t picture, uint32_t x, uint32_t y) {
        return Entry{name, 4, 1, fields({{32, kind}, {16, picture}, {16, 0}, {16, x}, {16, y}, {32, ref(12)}})};
    };
    // The lights' parts, one bulb at a time with its cue, round and back again.
    std::vector<std::vector<uint16_t>> lights = {{0}, {1, 1}, {2}, {3}};
    const auto part = [&lights](uint16_t mark, uint16_t ms, uint16_t picture) {
        lights.push_back({5, mark, ms});
        lights.push_back({6, 0, 1, 0, 0});
        lights.push_back({7, picture, 0});
        lights.push_back({5, 0, 65535});
    };
    part(181, 200, 950);
    part(182, 200, 951);
    part(191, 300, 952);
    part(189, 200, 953);
    part(190, 300, 954);
    const std::vector<uint16_t> clockwise = {1, 5, 2, 5, 3, 5, 4, 5};
    for (const uint16_t mark : {179, 180})
        for (size_t b = 0; b < 8; ++b) {
            const uint16_t cue = mark == 179 ? clockwise[b] : clockwise[7 - b];
            lights.push_back({5, uint16_t(b == 0 ? mark : 0), 100});
            lights.push_back({6, 0, 1, uint16_t(10 * b), 0});
            lights.push_back({7, uint16_t(900 + cue), 0});
            lights.push_back({10, cue});
            if (b == 7)
                lights.push_back({11, mark});
        }
    lights.push_back({5, 32767, 65535});
    Entry lightsEntry = animation("RGlightsSpooky", lights);
    lightsEntry.cls = 6;
    Entry sign = animation("RGinsertCoin", {{0},
                                            {1, 1},
                                            {2},
                                            {3},
                                            {5, 178, 250},
                                            {6, 0, 1, 205, 348},
                                            {7, 1131, 0},
                                            {5, 0, 250},
                                            {6, 0, 65535},
                                            {11, 178},
                                            {5, 177, 125},
                                            {6, 0, 1, 205, 348},
                                            {7, 1131, 0},
                                            {5, 0, 65535},
                                            {5, 32767, 65535}});
    sign.cls = 6;
    Entry won =
        animation("RGprizeWon",
                  {{0}, {1, 1}, {2}, {3}, {5, 1, 500}, {6, 0, 1, 0, 0}, {7, 800, 0}, {9, 1251, 0}, {5, 32767, 65535}});
    won.cls = 6;
    const std::vector<Entry> entries = {
        {"theMummyApplication", 0, 1, fields({{32, 0}})},
        {"theRedemptionGameScene", 1, 1,
         fields({{32, ref(2)},  {32, ref(4)},  {32, ref(5)},  {32, ref(6)},  {32, ref(7)}, {32, ref(8)},
                 {32, ref(9)},  {32, 191},     {32, 180},     {32, 179},     {32, 189},    {32, 190},
                 {32, ref(10)}, {32, ref(10)}, {32, ref(10)}, {16, 128},     {16, 340},    {16, 286},
                 {16, 402},     {32, 178},     {32, 177},     {32, ref(11)}, {16, 14},     {16, 10000},
                 {32, 1256},    {32, 28},      {32, 1254},    {32, 1243},    {32, 1255}})},
        {"rgActivityScene", 2, 4, scene},
        {"theRedemptionGameButtons", 3, 2, buttons},
        prize("rgScarab", 3, 1189, 250, 118),
        prize("rgCheeseburger", 1, 1186, 368, 118),
        prize("rgScoobySnacks", 0, 1190, 250, 206),
        prize("rgSandburger", 2, 1188, 368, 206),
        prize("rgSandStatue", 2, 1192, 368, 206),
        {"rgDemoAnimations", 5, 2, fields({{32, 181}, {32, 182}})},
        lightsEntry,
        sign,
        won,
    };
    return makeScripts(classes, entries);
}

void testPrizeMachine(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", prizeMachine()));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    PrizeMachine read;
    CHECK(!readPrizeMachine(file, 2, read));
    CHECK(read.activity.background.index == 31 && read.activity.backTo == 24 && read.activity.buttons.size() == 2);
    CHECK(read.scarab.kind == 3 && read.scarab.picture.index == 1189 && read.scarab.at.x == 250);
    CHECK(read.statue.picture.index == 1192 && read.snacks.at.y == 206 && read.snacks.animation == 12);
    CHECK(read.demos == std::vector<uint16_t>({181, 182}) && read.starting == 191 && read.clockwise == 179);
    CHECK(read.lights == 10 && read.slotTo.x == 286 && read.coinBlinks == 178 && read.coinSign == 11);
    CHECK(read.noCoin->index == 14 && read.noCoin->file == 10000 && read.lose->index == 1255);

    image::Image square;
    square.w = square.h = 10;
    square.rgba.assign(10 * 10 * 4, 255);
    const ScreenPlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    const ScreenPlayer::LineInfo second = [](const ResourceRef &) { return ScenePlayer::LineSound{1000, {}}; };
    // Waits for the light to come to `corner`, 4 for between two.
    const auto waitFor = [](PrizeMachinePlayer &machine, uint32_t corner) {
        for (int ms = 0; ms < 10000 && !(machine.playing() && machine.lightAt() == corner); ms += 10)
            machine.advance(10);
        return machine.playing() && machine.lightAt() == corner;
    };
    const auto press = [&](PrizeMachinePlayer &machine) { machine.clickAt(290, 303, pictureOf); };

    // No coin: the sign blinks and Shaggy says so; Stop takes no click.
    ScenePlayer poor;
    PrizeMachinePlayer empty;
    CHECK(!empty.open(file, poor, second, 1));
    CHECK(empty.setsMusic() && empty.music()->index == 1151 && !empty.playing());
    CHECK(empty.cursorAt(200, 370, pictureOf) == 159 && empty.cursorAt(290, 303, pictureOf) == 100);
    CHECK(shows(empty, 1131, 205, 348) && shows(empty, 1189, 250, 118) && shows(empty, 1190, 250, 206));
    empty.clickAt(200, 370, pictureOf);
    const std::vector<ResourceRef> shaggy = empty.takeLines();
    CHECK(shaggy.size() == 1 && shaggy[0].index == 14 && shaggy[0].file == 10000);
    empty.clickAt(590, 8, pictureOf);
    CHECK(empty.leaving() && empty.leavingTo() == 24u);

    // The coin goes in, Scooby says how to play, and the light goes round.
    ScenePlayer game;
    game.setItem(3, true);
    PrizeMachinePlayer machine;
    CHECK(!machine.open(file, game, second, 2));
    CHECK(machine.cursorAt(200, 370, pictureOf) == 141);
    machine.clickAt(200, 370, pictureOf);
    CHECK(heard(machine.takeSounds(), 1254) && heard(machine.takeLines(), 28));
    CHECK(!game.hasItem(3) && game.flag(89) && machine.cursorAt(200, 370, pictureOf) == kNoCursor);
    // A miss: Stop between two corners.
    CHECK(waitFor(machine, 4) && machine.cursorAt(290, 303, pictureOf) == 159);
    (void)machine.takeSounds();
    press(machine);
    const std::vector<ResourceRef> missed = machine.takeSounds();
    CHECK(missed.size() == 2 && missed[0].index == 1243 && missed[1].index == 1255 && !machine.playing());
    // The bottom left's Snacks: six more, the prize's animation, and on.
    CHECK(waitFor(machine, 3));
    press(machine);
    machine.advance(10);
    CHECK(game.flag(83) && game.variable(0) == 6 && !machine.holds(3) && !shows(machine, 1190, 250, 206));
    CHECK(shows(machine, 800, 0, 0) && machine.cursorAt(290, 303, pictureOf) == kNoCursor);
    machine.advance(600);
    CHECK(!shows(machine, 800, 0, 0) && !machine.leaving());
    // An empty window is a miss.
    CHECK(waitFor(machine, 3));
    press(machine);
    CHECK(!machine.playing() && !shows(machine, 800, 0, 0));
    machine.escape();
    CHECK(!machine.leaving());
    CHECK(waitFor(machine, 1));
    machine.escape();
    CHECK(machine.leaving() && machine.leavingTo() == 24u);

    // The scarab: flag 84, and out with it.
    PrizeMachinePlayer again;
    CHECK(!again.open(file, game, second, 3));
    CHECK(!again.holds(3) && again.holds(0) && waitFor(again, 0));
    press(again);
    again.advance(600);
    CHECK(game.flag(80) && game.flag(84) && again.leaving() && again.leavingTo() == 24u && !game.flag(85));

    // The last two won: the machine breaks down, flag 85, and back.
    PrizeMachinePlayer last;
    CHECK(!last.open(file, game, second, 4));
    CHECK(waitFor(last, 1));
    press(last);
    last.advance(600);
    CHECK(game.flag(81) && !last.leaving() && waitFor(last, 2));
    press(last);
    last.advance(600);
    CHECK(game.flag(82) && game.flag(85) && !last.leaving() && shows(last, 954, 0, 0));
    last.advance(400);
    CHECK(last.leaving() && last.leavingTo() == 24u);
}

// The pulley puzzle, cut down: two fish of 1 lb at 100,400 and one of
// 2 lb at 200,400, each on its basket; two barrels whose drums, layer
// 4, are at 300,100 and 400,100, each against 2 lb. A barrel's move
// takes 100 ms, then its cue, and drops it 20 or lifts it; the rope's
// layer 5 rises 50 a stage. Each of Ishmael's parts takes 200 ms and
// says 800 and its number.
std::vector<uint8_t> pulleyPuzzle() {
    const std::vector<std::pair<std::string, uint16_t>> classes = {{"MummyApplication", 4},
                                                                   {"BoatPuzzleScene", 40},
                                                                   {"ActivityScene", 10},
                                                                   {"ThreeStateButton", 26},
                                                                   {"BoatPuzzleLevelList", 4},
                                                                   {"BoatPuzzleLevel", 12},
                                                                   {"BoatPuzzleFishCount", 4},
                                                                   {"BoatPuzzleCounterweightList", 4},
                                                                   {"BoatPuzzleCounterweight", 8},
                                                                   {"BoatPuzzleRope", 16},
                                                                   {"Label", 4},
                                                                   {"BoatPuzzlePileOfFishList", 4},
                                                                   {"BoatPuzzlePileOfFish", 40},
                                                                   {"BoatPuzzleFish", 20},
                                                                   {"BoatPuzzleBucketList", 4},
                                                                   {"BoatPuzzleBucket", 12},
                                                                   {"Animation", 10}};
    constexpr uint32_t kOne = 0x3f800000;
    constexpr uint32_t kTwo = 0x40000000;
    const auto activity = [](uint16_t kind, uint32_t value) {
        return fields({{16, kind}, {32, value}, {16, 0}, {16, 0}});
    };
    std::vector<uint8_t> scene = activity(1, 17);
    for (const std::vector<uint8_t> &r : {activity(2, 1140), activity(0, ref(3)), activity(3, 28)})
        scene.insert(scene.end(), r.begin(), r.end());
    const auto barrel = [](const std::string &name, uint16_t x) {
        std::vector<std::vector<uint16_t>> r = {
            {0}, {1, 84}, {2}, {3}, {5, 2, 65535}, {6, 4, 1, x, 100}, {7, 500, 0}, {6, 83, 1, x, 300}, {7, 501, 0}};
        for (const uint16_t part : {88, 89, 90, 91, 92, 93}) {
            const uint16_t y = part == 88 ? 140 : part == 89 || part == 91 ? 120 : 100;
            r.insert(r.end(), {{5, part, 100},
                               {6, 4, 1, x, y},
                               {7, 500, 0},
                               {6, 83, 1, x, 300},
                               {7, 501, 0},
                               {5, 0, 100},
                               {10, 0},
                               {5, 0, 65535}});
        }
        r.push_back({5, 32767, 65535});
        Entry e = animation(name, r);
        e.cls = 16;
        return e;
    };
    std::vector<std::vector<uint16_t>> rope = {{0}, {1, 6}, {2}, {3}, {5, 2, 65535}, {6, 5, 1, 50, 250}, {7, 600, 0}};
    for (const auto &[part, y] :
         std::vector<std::pair<uint16_t, uint16_t>>{{117, 200}, {118, 150}, {121, 250}, {122, 200}})
        rope.insert(rope.end(), {{5, part, 100}, {6, 5, 1, 50, y}, {7, 600, 0}, {9, 1193, 0}, {5, 0, 65535}});
    rope.push_back({5, 32767, 65535});
    Entry ropeEntry = animation("IPropesSpooky", rope);
    ropeEntry.cls = 16;
    std::vector<std::vector<uint16_t>> ishmael = {{0}, {1, 1}, {2}, {3}, {5, 2, 65535}, {6, 0, 1, 0, 0}, {7, 700, 0}};
    for (const uint16_t part : {94, 95, 96, 97, 241, 242, 243})
        ishmael.insert(ishmael.end(),
                       {{5, part, 200}, {6, 0, 1, 0, 0}, {7, 701, 0}, {9, uint16_t(800 + part), 0}, {5, 0, 65535}});
    ishmael.push_back({5, 32767, 65535});
    Entry ishmaelEntry = animation("IPIshmaelDialog", ishmael);
    ishmaelEntry.cls = 16;
    const auto pile = [](const std::string &name, uint32_t weight, uint16_t x, uint32_t fish) {
        return Entry{name, 12, 1,
                     fields({{32, weight},
                             {16, x},
                             {16, 400},
                             {16, 0},
                             {16, 65535},
                             {32, ref(fish)},
                             {32, 408},
                             {16, x},
                             {16, 400},
                             {32, 434},
                             {16, x},
                             {16, 420},
                             {32, 455},
                             {16, x},
                             {16, 430}})};
    };
    const std::vector<Entry> entries = {
        {"theMummyApplication", 0, 1, fields({{32, 0}})},
        {"theBoatPuzzleGameScene", 1, 1,
         fields({{32, ref(2)},
                 {32, ref(4)},
                 {32, ref(14)},
                 {32, ref(19)},
                 {32, ref(24)},
                 {32, 432},
                 {16, 57},
                 {16, 0},
                 {32, 413},
                 {16, 26},
                 {16, 0},
                 {32, 22}})},
        {"bpActivityScene", 2, 4, scene},
        {"theBoatPuzzleGameButtons", 3, 1,
         fields({{32, 0},
                 {16, 1201},
                 {16, 587},
                 {16, 4},
                 {16, 1454},
                 {16, 10000},
                 {16, 1453},
                 {16, 10000},
                 {16, 1453},
                 {16, 10000},
                 {32, 157}})},
        {"bpLevels", 4, 1, fields({{32, ref(5)}})},
        {"bpLevelsSpooky", 5, 3,
         fields({{32, ref(6)},
                 {32, ref(7)},
                 {32, ref(10)},
                 {32, ref(6)},
                 {32, ref(7)},
                 {32, ref(10)},
                 {32, ref(6)},
                 {32, ref(7)},
                 {32, ref(10)}})},
        {"bpFishCountSpooky01", 6, 2, fields({{32, 2}, {32, 1}})},
        {"bpBucketsSpooky01", 7, 2, fields({{32, ref(8)}, {32, ref(9)}})},
        {"bpCounterWeight2lb", 8, 1, fields({{32, 456}, {32, kTwo}})},
        {"bpCounterWeight2lbToo", 8, 1, fields({{32, 457}, {32, kTwo}})},
        {"bpSpookyRope", 9, 1, fields({{32, ref(23)}, {32, ref(11)}, {32, ref(12)}, {16, 35}, {16, 137}})},
        {"bpSpookyRopeUp", 10, 3, fields({{32, 117}, {32, 118}, {32, 65535 | (65535u << 16)}})},
        {"bpSpookyRopeDown", 10, 3, fields({{32, 65535 | (65535u << 16)}, {32, 121}, {32, 122}})},
        {"bpUnused", 10, 1, fields({{32, 0}})},
        {"bpPilesOfFish", 11, 2, fields({{32, ref(15)}, {32, ref(16)}})},
        pile("bpPileOfFish1lb", kOne, 100, 17),
        pile("bpPileOfFish2lb", kTwo, 200, 18),
        {"bpFish1lb", 13, 1, fields({{32, 440}, {32, 106}, {32, kOne}, {32, 1190}, {32, 1191}})},
        {"bpFish2lb", 13, 1, fields({{32, 439}, {32, 107}, {32, kTwo}, {32, 1190}, {32, 1191}})},
        {"bpBuckets", 14, 2, fields({{32, ref(20)}, {32, ref(21)}})},
        {"bpBucket01", 15, 1, fields({{32, ref(22)}, {16, 5}, {16, 10}, {16, 0}, {16, 65531}})},
        {"bpBucket02", 15, 1, fields({{32, ref(25)}, {16, 5}, {16, 10}, {16, 0}, {16, 65531}})},
        barrel("IPpulley_05", 300),
        ropeEntry,
        ishmaelEntry,
        barrel("IPpulley_04", 400),
    };
    return makeScripts(classes, entries);
}

void testPulleyPuzzle(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", pulleyPuzzle()));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    PulleyPuzzle read;
    CHECK(!readPulleyPuzzle(file, 0, 2, read));
    CHECK(read.activity.background.index == 17 && read.activity.backTo == 28 && read.firstLine->index == 22);
    CHECK(read.baskets.size() == 2 && read.baskets[1].weight == 2.0f && read.baskets[0].count == 2);
    CHECK(read.baskets[0].step.y == -1 && read.baskets[1].fish.cursor == 107 && read.baskets[0].labelAt.y == 430);
    CHECK(read.barrels.size() == 2 && read.barrels[1].label.index == 457 && read.barrels[0].step.y == -5);
    CHECK(read.ropeUp == std::vector<uint16_t>({117, 118, 65535}) && read.ishmaelBelow.y == 137);
    CHECK(read.ropeMask.index == 432 && read.cloth.index == 413 && read.clothAt.x == 26);
    CHECK(bool(readPulleyPuzzle(file, 1, 0, read)));

    image::Image square;
    square.w = square.h = 10;
    square.rgba.assign(10 * 10 * 4, 255);
    const ScreenPlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    const ScreenPlayer::LineInfo second = [](const ResourceRef &) { return ScenePlayer::LineSound{1000, {}}; };
    const auto ishmaelSays = [](std::vector<ResourceRef> sounds, uint16_t part) {
        return std::any_of(sounds.begin(), sounds.end(),
                           [part](const ResourceRef &s) { return s.index == 800 + part; });
    };

    // The line on coming in, the pointer hidden; Ishmael hangs below the rope.
    ScenePlayer game;
    PulleyPuzzlePlayer pulleys;
    CHECK(!pulleys.open(file, game, pictureOf, second, 5));
    CHECK(pulleys.setsMusic() && pulleys.music()->index == 1140 && heard(pulleys.takeLines(), 22));
    CHECK(pulleys.cursorAt(105, 405, pictureOf) == kNoCursor && shows(pulleys, 500, 300, 100));
    pulleys.clickAt(105, 405, pictureOf);
    CHECK(!pulleys.holding());
    pulleys.advance(1000);
    CHECK(pulleys.playing() && shows(pulleys, 700, 15, 113) && shows(pulleys, 456, 303, 319));

    // A fish of 1 lb to the second barrel: lighter than its 2 lb still.
    pulleys.clickAt(105, 405, pictureOf);
    CHECK(pulleys.holding() == 0u && heard(pulleys.takeSounds(), 1190));
    CHECK(pulleys.cursorAt(0, 0, pictureOf) == 106);
    pulleys.clickAt(405, 105, pictureOf);
    CHECK(!pulleys.holding() && heard(pulleys.takeSounds(), 1191));
    CHECK(pulleys.inBarrel(1) == std::vector<size_t>({0}) && shows(pulleys, 440, 400, 100));
    // With the 2 lb fish too it goes down, too heavy, and Ishmael says so.
    pulleys.clickAt(205, 405, pictureOf);
    pulleys.clickAt(405, 105, pictureOf);
    CHECK(pulleys.inBarrel(1) == std::vector<size_t>({0, 1}) && shows(pulleys, 439, 400, 95));
    pulleys.advance(150);
    CHECK(ishmaelSays(pulleys.takeSounds(), 94) && shows(pulleys, 500, 400, 140) && shows(pulleys, 439, 400, 135));
    // Too heavy takes no more fish; the 2 lb fish taken out lifts it.
    pulleys.clickAt(105, 405, pictureOf);
    pulleys.clickAt(405, 145, pictureOf);
    CHECK(pulleys.holding() == 0u && pulleys.inBarrel(1).size() == 2);
    pulleys.clickAt(105, 405, pictureOf);
    CHECK(!pulleys.holding());
    pulleys.clickAt(405, 135, pictureOf);
    CHECK(pulleys.holding() == 1u && pulleys.inBarrel(1) == std::vector<size_t>({0}));
    pulleys.advance(150);
    CHECK(shows(pulleys, 500, 400, 100));
    // A fish goes back only to its own basket.
    pulleys.clickAt(105, 405, pictureOf);
    CHECK(pulleys.holding() == 1u);
    pulleys.clickAt(205, 405, pictureOf);
    CHECK(!pulleys.holding() && shows(pulleys, 439, 200, 400));

    // The fifth fish put down, back in a basket or not, has Ishmael
    // say a line; it balances the barrel, which he says too, and the
    // rope rises a stage.
    pulleys.clickAt(105, 405, pictureOf);
    pulleys.clickAt(405, 105, pictureOf);
    pulleys.advance(10);
    CHECK(ishmaelSays(pulleys.takeSounds(), 95));
    pulleys.advance(140);
    CHECK(pulleys.balanced(1) && ishmaelSays(pulleys.takeSounds(), 96));
    pulleys.advance(200);
    CHECK(pulleys.ropeStage() == 1 && shows(pulleys, 600, 50, 200));
    pulleys.clickAt(205, 405, pictureOf);
    pulleys.clickAt(305, 105, pictureOf);
    pulleys.advance(160);
    CHECK(pulleys.balanced(0) && pulleys.cursorAt(0, 0, pictureOf) == kNoCursor);
    // All balanced: the rope at the top, he climbs out, and on to the boat trip.
    pulleys.advance(200);
    CHECK(pulleys.ropeStage() == 2 && !pulleys.playing() && !pulleys.leaving());
    pulleys.advance(100);
    CHECK(shows(pulleys, 701, 0, 0) && !pulleys.leaving());
    pulleys.advance(200);
    CHECK(pulleys.leaving() && pulleys.leavingTo() == 27u && game.variable(23) == 1);

    // A basket's fish keep their places: the first taken out comes back
    // above the gap the second left.
    PulleyPuzzlePlayer gaps;
    CHECK(!gaps.open(file, game, pictureOf, second, 5));
    gaps.escape();
    gaps.advance(10);
    gaps.clickAt(105, 405, pictureOf);
    gaps.clickAt(405, 105, pictureOf);
    gaps.clickAt(105, 405, pictureOf);
    gaps.clickAt(305, 105, pictureOf);
    CHECK(gaps.inBarrel(1) == std::vector<size_t>({0}) && !gaps.holding());
    gaps.clickAt(405, 105, pictureOf);
    gaps.clickAt(105, 405, pictureOf);
    CHECK(!gaps.holding() && shows(gaps, 440, 100, 399) && !shows(gaps, 440, 100, 400));

    // Escape cuts the line short, then leaves for the dock; idle, Ishmael hints.
    PulleyPuzzlePlayer again;
    CHECK(!again.open(file, game, pictureOf, second, 6));
    again.escape();
    again.advance(10);
    CHECK(again.playing());
    again.advance(30010);
    CHECK(ishmaelSays(again.takeSounds(), 241));
    again.escape();
    CHECK(again.leaving() && again.leavingTo() == 28u);
}

// The fruit stall, cut down: Scooby at 300,200 with his basket 5,10
// to 60,30 from there; one fruit, 20 by 20, thrown straight up at 100
// pixels a second; the left crow throws it from 300,100 half a second
// into its flight, the right crow from 100,100; flights at least 3 s
// apart, and two crows on the ropes, each turn 2 s.
std::vector<uint8_t> fruitStall() {
    const std::vector<std::pair<std::string, uint16_t>> classes = {{"MummyApplication", 4},
                                                                   {"FoodFightScene", 10},
                                                                   {"Picture", 10},
                                                                   {"PhysicsAnimationInstance", 28},
                                                                   {"AnimationInstance", 10},
                                                                   {"FruitList", 10},
                                                                   {"TimerBirdList", 10},
                                                                   {"RawPictureList", 10},
                                                                   {"Sound", 4},
                                                                   {"ThreeStateButton", 26},
                                                                   {"Animation", 10}};
    const auto row = [](uint16_t kind, std::vector<std::pair<int, uint32_t>> values) {
        int bytes = 0;
        for (const auto &v : values)
            bytes += v.first / 8;
        for (; bytes < 8; bytes += 2)
            values.push_back({16, 0});
        values.insert(values.begin(), {16, kind});
        return fields(values);
    };
    std::vector<uint8_t> scene;
    for (const std::vector<uint8_t> &r : {row(0, {{32, 15}}),
                                          row(1, {{32, 1152}}),
                                          row(2, {{32, ref(2)}}),
                                          row(3, {{32, 21}}),
                                          row(4, {{32, ref(3)}}),
                                          row(5, {{32, 0x3e99999a}}),
                                          row(6, {{32, ref(5)}}),
                                          row(7, {{16, 300}, {16, 100}}),
                                          row(8, {{16, 100}, {16, 100}}),
                                          row(9, {{32, ref(8)}}),
                                          row(10, {{32, ref(9)}}),
                                          row(11, {{32, ref(10)}}),
                                          row(12, {{16, 2000}, {16, 1500}, {16, 1000}}),
                                          row(13, {{32, 1000}}),
                                          row(14, {{32, 20}}),
                                          row(15, {{16, 5}, {16, 10}, {16, 60}, {16, 30}}),
                                          row(16, {{32, ref(13)}}),
                                          row(17, {{16, 64}, {16, 128}, {16, 74}, {16, 128}}),
                                          row(18, {{16, 3000}, {16, 3000}, {16, 2000}}),
                                          row(19, {{32, ref(14)}}),
                                          row(20, {{32, ref(15)}}),
                                          row(21, {{32, ref(15)}}),
                                          row(22, {{32, 4300}}),
                                          row(23, {{32, 345}}),
                                          row(24, {{32, ref(16)}})})
        scene.insert(scene.end(), r.begin(), r.end());
    const auto instance = [](const std::string &name, uint32_t animation, uint16_t x, uint16_t y, uint16_t depth) {
        return Entry{name, 4, 1, fields({{32, ref(animation)}, {16, x}, {16, y}, {16, depth}})};
    };
    const auto keyed = [](const std::string &name, uint16_t cls, const std::vector<uint32_t> &entries) {
        std::vector<uint8_t> out;
        for (const uint32_t e : entries) {
            const std::vector<uint8_t> r = fields({{16, 0}, {32, ref(e)}, {32, 0}});
            out.insert(out.end(), r.begin(), r.end());
        }
        return Entry{name, cls, uint32_t(entries.size()), out};
    };
    std::vector<uint8_t> digits;
    for (uint32_t d = 0; d < 10; ++d) {
        const std::vector<uint8_t> r = fields({{16, 0}, {16, 1166 + d}, {16, 0}, {32, 0}});
        digits.insert(digits.end(), r.begin(), r.end());
    }
    const auto anim = [](const std::string &name, std::vector<std::vector<uint16_t>> records) {
        records.insert(records.begin(), {{0}, {1, 1}, {2}, {3}});
        records.push_back({5, 32767, 65535});
        Entry e = animation(name, records);
        e.cls = 10;
        return e;
    };
    // A part of one picture for `ms`, then a held frame with its cue.
    const auto part = [](std::vector<std::vector<uint16_t>> &out, uint16_t mark, uint16_t ms, uint16_t picture,
                         uint16_t cue, uint16_t sound = 0) {
        out.insert(out.end(), {{5, mark, ms}, {6, 0, 1, 0, 0}, {7, picture, 0}});
        if (sound)
            out.push_back({9, sound, 0});
        out.insert(out.end(), {{5, 0, 65535}, {10, cue}});
    };
    std::vector<std::vector<uint16_t>> scooby;
    part(scooby, 2, 100, 900, 0);
    part(scooby, 60, 100, 901, 0);
    part(scooby, 61, 100, 902, 0);
    std::vector<std::vector<uint16_t>> fruit;
    part(fruit, 56, 100, 910, 0);
    part(fruit, 57, 100, 911, 1, 1175);
    std::vector<std::vector<uint16_t>> birds;
    part(birds, 49, 500, 920, 0);
    part(birds, 50, 500, 921, 1);
    part(birds, 47, 500, 922, 0);
    part(birds, 48, 500, 923, 1);
    std::vector<std::vector<uint16_t>> timer;
    part(timer, 2, 100, 930, 0);
    timer.insert(
        timer.end(),
        {{5, 62, 200}, {6, 0, 1, 0, 0}, {7, 931, 0}, {9, 1177, 0}, {5, 0, 100}, {6, 0, 65535}, {10, 0}, {5, 0, 65535}});
    const std::vector<Entry> entries = {
        {"theMummyApplication", 0, 1, fields({{32, 0}})},
        {"theFoodFightScene", 1, 25, scene},
        {"theForegroundPicture", 2, 1, fields({{16, 100}, {16, 0}, {16, 0}, {16, 0}, {16, 1101}})},
        {"scoobyPhysicsInstance", 3, 1,
         fields({{32, ref(4)}, {32, 0}, {32, 0}, {16, 0}, {16, 0}, {16, 85}, {16, 225}, {32, 2}, {32, 2}})},
        instance("scoobyAnimationInstance", 17, 300, 200, 501),
        keyed("theThrownFruit", 5, {6}),
        {"fruit01PhysicsInstance", 3, 1,
         fields({{32, ref(7)},
                 {32, uint32_t(-100)},
                 {32, uint32_t(-100)},
                 {16, 0},
                 {16, 0},
                 {16, 20},
                 {16, 20},
                 {32, 0},
                 {32, 0}})},
        instance("fruit01AnimationInstance", 18, 0, 0, 301),
        instance("birdLeftAnimationInstance", 19, 0, 0, 401),
        instance("birdRightAnimationInstance", 19, 0, 0, 401),
        keyed("theTimerBirds", 6, {11, 12}),
        instance("timerBird01AnimationInstance", 20, 526, 123, 201),
        instance("timerBird02AnimationInstance", 20, 546, 123, 201),
        {"theCounterPictures", 7, 10, digits},
        {"theCatchDialogSounds", 8, 2, fields({{16, 361}, {16, 0}, {16, 357}, {16, 0}})},
        {"theCatchEffectSounds", 8, 1, fields({{16, 1171}, {16, 0}})},
        {"theFoodFightButtons", 9, 1,
         fields({{32, 0},
                 {16, 1201},
                 {16, 587},
                 {16, 4},
                 {16, 1454},
                 {16, 10000},
                 {16, 1453},
                 {16, 10000},
                 {16, 1453},
                 {16, 10000},
                 {32, 157}})},
        anim("FFscooby", scooby),
        anim("FFfruit_01", fruit),
        anim("FFbirds", birds),
        anim("FFtimerBird", timer),
    };
    return makeScripts(classes, entries);
}

void testFruitStall(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", fruitStall()));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    FruitStall read;
    CHECK(!readFruitStall(file, 1, read));
    CHECK(read.background.index == 15 && read.music->index == 1152 && read.backTo == 21);
    CHECK(read.foreground.picture.index == 100 && read.foreground.depth == 1101 && read.buttons.size() == 1);
    CHECK(read.scooby.look.at.x == 300 && read.scooby.look.depth == 501 && read.scooby.boxTo.x == 85);
    CHECK(read.speed > 0.29f && read.speed < 0.31f && read.gravity == 1000.0f && read.tickMs == 20);
    CHECK(read.fruit.size() == 1 && read.fruit[0].risingLeast == -100 && read.fruit[0].boxTo.y == 20);
    CHECK(read.throwRight.x == 300 && read.throwLeft.x == 100 && read.timerCrows.size() == 2);
    CHECK(read.timerMs == 1500 && read.flightGapMs == 3000 && read.basketTo.x == 60 && read.digits.size() == 10);
    CHECK(read.tensAt.x == 64 && read.unitsAt.x == 74 && read.catchLines.size() == 2 && read.firstLine->index == 345);

    image::Image square;
    square.w = square.h = 10;
    square.rgba.assign(10 * 10 * 4, 255);
    const ScreenPlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    const ScreenPlayer::LineInfo second = [](const ResourceRef &) { return ScenePlayer::LineSound{1000, {}}; };
    const auto has = [](const std::vector<ResourceRef> &sounds, uint16_t index) {
        return std::any_of(sounds.begin(), sounds.end(), [index](const ResourceRef &s) { return s.index == index; });
    };

    // The opening line; Escape cuts it short, and the crows start.
    ScenePlayer game;
    FruitStallPlayer stall;
    CHECK(!stall.open(file, game, second, 1));
    CHECK(stall.setsMusic() && heard(stall.takeLines(), 345) && !stall.playing());
    CHECK(shows(stall, 900, 300, 200) && shows(stall, 1166, 64, 128) && shows(stall, 930, 526, 123));
    stall.escape();
    CHECK(stall.playing() && !stall.leaving());
    // The arrow over the top band; below it Scooby is the pointer, and none shows.
    CHECK(stall.cursorAt(300, 99, pictureOf) == kArrowCursor && stall.cursorAt(300, 100, pictureOf) == kNoCursor);
    // The left crow flies, throws its fruit from its point, and it falls into the basket.
    stall.advance(20);
    CHECK(shows(stall, 920, 0, 0));
    stall.advance(600);
    CHECK(stall.fruit().size() == 1 && shows(stall, 921, 0, 0));
    stall.advance(700);
    CHECK(stall.fruit().empty() && game.variable(0) == 1 && heard(stall.takeLines(), 361));
    CHECK(has(stall.takeSounds(), 1171) && shows(stall, 1167, 74, 128));
    // Scooby walks after the pointer; a fruit missed splats.
    stall.moveTo(100, 300, pictureOf);
    stall.advance(200);
    CHECK(stall.scooby().x < 300 && shows(stall, 901, stall.scooby().x, 200));
    stall.advance(520);
    CHECK(stall.timerCrows() == 2 && has(stall.takeSounds(), 1177));
    stall.moveTo(600, 300, pictureOf);
    stall.advance(2500);
    CHECK(stall.timerCrows() == 1 && stall.fruit().size() == 1);
    stall.advance(1000);
    CHECK(has(stall.takeSounds(), 1175) && stall.fruit().empty() && game.variable(0) == 1);
    // The last crow on the ropes gone, two turns of 2 s later, the game ends.
    stall.advance(2000);
    CHECK(!stall.leaving());
    stall.advance(1500);
    CHECK(stall.leaving() && stall.leavingTo() == 21u);

    // The jar leaves at any time.
    FruitStallPlayer again;
    CHECK(!again.open(file, game, second, 2));
    again.clickAt(590, 8, pictureOf);
    CHECK(again.leaving() && again.leavingTo() == 21u);
}

// The menus, cut down: the main menu, the level screen, the Sound
// screen, the Quit screen with Scooby, and Sign In with three letters.
std::vector<uint8_t> menus() {
    const std::vector<std::pair<std::string, uint16_t>> classes = {{"MummyApplication", 4},
                                                                   {"MainMenuScene", 20},
                                                                   {"ThreeStateButton", 26},
                                                                   {"LevelScene", 24},
                                                                   {"SoundScene", 32},
                                                                   {"Slider", 18},
                                                                   {"QuitScene", 20},
                                                                   {"Animation", 10},
                                                                   {"SignInScene", 56},
                                                                   {"TextDisplay", 10},
                                                                   {"SelectableTextDisplay", 22},
                                                                   {"Letter", 8},
                                                                   {"CharacterToLetterMap", 6}};
    // Buttons 20 pixels across, in a row from x 10, 30 apart.
    const auto buttons = [](std::initializer_list<uint32_t> ids, int y) {
        std::vector<uint8_t> out;
        int x = 10;
        for (uint32_t id : ids) {
            const std::vector<uint8_t> r = fields({{32, id},
                                                   {16, 201},
                                                   {16, uint32_t(x)},
                                                   {16, uint32_t(y)},
                                                   {16, 600 + id},
                                                   {16, 0},
                                                   {16, 700 + id},
                                                   {16, 0},
                                                   {16, 800 + id},
                                                   {16, 0},
                                                   {32, 159}});
            out.insert(out.end(), r.begin(), r.end());
            x += 30;
        }
        return out;
    };
    const auto slider = [](uint32_t y) {
        return fields({{16, 201}, {16, 305}, {16, y}, {16, 505}, {16, y}, {16, 1834}, {16, 0}, {32, 100}});
    };
    Entry scooby = animation("QUITscooby", {{0},
                                            {1, 1},
                                            {2},
                                            {3},
                                            {5, 2, 65535},
                                            {6, 0, 1, 425, 284},
                                            {7, 955, 0},
                                            {5, 145, 65535},
                                            {6, 0, 1, 425, 284},
                                            {7, 957, 0},
                                            {5, 146, 65535},
                                            {6, 0, 1, 425, 284},
                                            {7, 956, 0},
                                            {5, 147, 67},
                                            {6, 0, 1, 360, 256},
                                            {7, 971, 0},
                                            {9, 397, 10000},
                                            {5, 0, 67},
                                            {10, 0},
                                            {5, 0, 67},
                                            {6, 0, 65535},
                                            {5, 148, 67},
                                            {6, 0, 1, 360, 256},
                                            {7, 971, 0},
                                            {9, 396, 10000},
                                            {5, 0, 67},
                                            {10, 0},
                                            {5, 32767, 65535}});
    scooby.cls = 7;
    const auto letters = [](uint32_t first) {
        return fields({{32, 6},
                       {16, first},
                       {16, 0},
                       {32, 7},
                       {16, first + 1},
                       {16, 0},
                       {32, 8},
                       {16, first + 2},
                       {16, 0},
                       {32, 42},
                       {16, 1807},
                       {16, 0}});
    };
    const auto row = [](uint32_t y) {
        return fields(
            {{16, 201}, {16, 188}, {16, y}, {32, ref(17)}, {32, ref(18)}, {16, 1632}, {16, 0}, {16, 174}, {16, y - 1}});
    };
    std::vector<uint8_t> rows = row(169);
    const std::vector<uint8_t> second = row(202);
    rows.insert(rows.end(), second.begin(), second.end());
    const std::vector<Entry> entries = {
        {"theMummyApplication", 0, 1, fields({{32, 0}})},
        {"theMainMenuScene", 1, 1,
         fields({{16, 21}, {16, 0}, {32, 0xffffffffu}, {16, 498}, {16, 0}, {16, 499}, {16, 0}, {32, ref(2)}})},
        {"theMainMenuButtons", 2, 4, buttons({0, 1, 2, 3}, 300)},
        {"theLevelScene", 3, 1,
         fields({{16, 20},
                 {16, 0},
                 {16, 1144},
                 {16, 0},
                 {16, 497},
                 {16, 0},
                 {16, 495},
                 {16, 0},
                 {16, 496},
                 {16, 0},
                 {32, ref(4)}})},
        {"theLevelButtons", 2, 3, buttons({0, 1, 2}, 300)},
        {"theSoundScene", 4, 1,
         fields({{16, 35},
                 {16, 0},
                 {16, 1144},
                 {16, 0},
                 {16, 1243},
                 {16, 0},
                 {16, 497},
                 {16, 0},
                 {32, ref(6)},
                 {32, ref(7)},
                 {32, ref(8)},
                 {32, ref(9)}})},
        {"theSoundButtons", 2, 1, buttons({0}, 4)},
        {"theMusicSlider", 5, 1, slider(281)},
        {"theDialogSlider", 5, 1, slider(421)},
        {"theEffectsSlider", 5, 1, slider(351)},
        {"theQuitScene", 6, 1, fields({{16, 29}, {16, 0}, {32, 0xffffffffu}, {32, ref(11)}, {32, ref(12)}, {32, 50}})},
        {"theQuitButtons", 2, 2, buttons({0, 1}, 180)},
        scooby,
        {"theSignInScene", 8, 1,
         fields({{16, 33},   {16, 0}, {16, 1144}, {16, 0}, {32, ref(14)}, {32, ref(15)}, {32, ref(16)}, {32, ref(19)},
                 {16, 1286}, {16, 0}, {16, 958},  {16, 0}, {16, 959},     {16, 0},       {16, 957},     {16, 0},
                 {16, 960},  {16, 0}, {16, 956},  {16, 0}, {16, 961},     {16, 0},       {32, 30000}})},
        {"theSignInButtons", 2, 9, buttons({0, 1, 2, 3, 4, 5, 6, 7, 8}, 400)},
        {"theSignInTextDiplay", 9, 1, fields({{16, 201}, {16, 219}, {16, 111}, {32, ref(17)}})},
        {"theSignInScrollWindowTextDisplays", 10, 2, rows},
        {"theSignInScrollFont", 11, 4, letters(1808)},
        {"theSignInScrollHighlightFont", 11, 4, letters(1771)},
        {"theLetterMap", 12, 4,
         fields({{16, 0x6161}, {32, 6}, {16, 0x6262}, {32, 7}, {16, 0x6363}, {32, 8}, {16, 0x2020}, {32, 42}})},
    };
    return makeScripts(classes, entries);
}

void testMenus(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", menus()));
    ScriptFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    image::Image square;
    square.w = square.h = 20;
    square.rgba.assign(20 * 20 * 4, 255);
    const ScreenPlayer::PictureOf pictureOf = [&square](const ResourceRef &) { return &square; };
    const ScreenPlayer::LineInfo second = [](const ResourceRef &) { return ScenePlayer::LineSound{1000, {}}; };
    // The middle of button `n` of a row at `y`.
    const auto at = [](int n) { return 20 + 30 * n; };
    ScenePlayer game;

    // The main menu: New Mystery's line as the pointer comes over it, and Play back to variable 2's place.
    MainMenuPlayer menu;
    CHECK(!menu.open(file, game, second));
    CHECK(menu.background()->index == 21);
    menu.moveTo(at(2), 310, pictureOf);
    std::vector<ResourceRef> lines = menu.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 498);
    menu.moveTo(at(0), 310, pictureOf);
    CHECK(menu.takeLines().empty());
    menu.clickAt(at(0), 310, pictureOf);
    CHECK(menu.leaving() && !menu.leavingTo());
    game.setVariable(2, 21);
    CHECK(!menu.open(file, game, second));
    menu.clickAt(at(0), 310, pictureOf);
    CHECK(menu.leavingTo() == 21u);
    CHECK(!menu.open(file, game, second));
    menu.clickAt(at(3), 310, pictureOf);
    CHECK(menu.leavingTo() == 9u);

    // The level screen: a level's name over it, and a click sets the
    // level, sets up the mystery, has the save written, and goes to the camp.
    LevelPlayer levels;
    CHECK(!levels.open(file, game, second, 2));
    levels.moveTo(at(2), 310, pictureOf);
    lines = levels.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 496);
    levels.clickAt(at(1), 310, pictureOf);
    CHECK(game.variable(3) == 1 && levels.leavingTo() == 12u);
    CHECK(game.variable(7) == 2 && game.variable(14) == 8 && game.variable(20) == 3);
    std::vector<SaveRequest> saves = levels.takeSaves();
    CHECK(saves.size() == 1 && saves[0].what == SaveRequest::kWrite);

    // The Sound screen: the knobs from variables 4 to 6. Only a knob takes
    // the mouse, followed while the pointer is on it, a step at a time as
    // a mouse moves.
    SoundPlayer sound;
    game.setVariable(4, 512);
    CHECK(!sound.open(file, game, pictureOf, second));
    CHECK(sound.knobAt(0) == 405 && sound.knobAt(2) == 305);
    const auto slide = [&](int from, int to, int y) {
        sound.pressAt(from, y, pictureOf);
        for (int x = from; to > from ? x < to : x > to; x += to > from ? 2 : -2)
            sound.moveTo(x, y, pictureOf);
        sound.moveTo(to, y, pictureOf);
    };
    sound.clickAt(305 + 100 + 10, 355, pictureOf);
    CHECK(game.variable(6) == 0 && sound.knobAt(2) == 305 && sound.takeSounds().empty());
    // Taken hold of 5 past its edge, it keeps there; Sound Effects is set,
    // and sounds, only as it is let go.
    slide(310, 410, 355);
    CHECK(sound.knobAt(2) == 405 && game.variable(6) == 0 && sound.takeSounds().empty());
    sound.releaseAt(410, 355, pictureOf);
    std::vector<ResourceRef> sounds = sound.takeSounds();
    CHECK(game.variable(6) == 512 && sound.knobAt(2) == 405 && sounds.size() == 1 && sounds[0].index == 1243);
    // Music is set as its knob moves, and stops at the track's end.
    slide(415, 600, 285);
    CHECK(game.variable(4) == 1024 && sound.knobAt(0) == 505);
    sound.releaseAt(600, 285, pictureOf);
    CHECK(game.variable(4) == 1024 && sound.takeSounds().empty() && sound.takeLines().empty());
    // Let go off the knob, it is let go the next time the pointer is over
    // it: Dialog says its line then.
    slide(310, 410, 425);
    sound.moveTo(410, 600, pictureOf);
    sound.releaseAt(410, 600, pictureOf);
    CHECK(game.variable(5) == 0 && sound.knobAt(1) == 405 && sound.takeLines().empty());
    sound.moveTo(410, 425, pictureOf);
    lines = sound.takeLines();
    CHECK(game.variable(5) == 512 && lines.size() == 1 && lines[0].index == 497);
    sound.clickAt(at(0), 10, pictureOf);
    CHECK(sound.leavingTo() == 8u);

    // The Quit screen: Scooby looks at the answer under the pointer; Yes ends the game at his cue, No goes back.
    QuitPlayer quit;
    CHECK(!quit.open(file, second));
    CHECK(quit.mark() == 2);
    quit.moveTo(at(0), 190, pictureOf);
    CHECK(quit.mark() == 146);
    quit.moveTo(at(1), 190, pictureOf);
    CHECK(quit.mark() == 145);
    quit.moveTo(600, 10, pictureOf);
    CHECK(quit.mark() == 2);
    quit.clickAt(at(0), 190, pictureOf);
    quit.moveTo(at(1), 190, pictureOf);
    CHECK(quit.mark() == 147);
    quit.advance(10);
    lines = quit.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 397 && !quit.leaving());
    CHECK(quit.takeSaves().empty());
    quit.advance(70);
    CHECK(quit.leaving() && quit.leavingTo() == 50u);
    saves = quit.takeSaves();
    CHECK(saves.size() == 1 && saves[0].what == SaveRequest::kWrite);
    CHECK(!quit.open(file, second));
    quit.clickAt(at(1), 190, pictureOf);
    quit.advance(10);
    quit.advance(70);
    CHECK(quit.leaving() && !quit.leavingTo());

    // Sign In: its first line; letters, a space only after one, rubbing out; Play.
    SignInPlayer signIn;
    CHECK(!signIn.open(file, {{"ab", 21}}, true, pictureOf, second, 1));
    CHECK(signIn.setsMusic() && signIn.music()->index == 1144);
    lines = signIn.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 958);
    signIn.clickAt(at(5), 410, pictureOf); // a space first does nothing
    signIn.clickAt(at(8), 410, pictureOf);
    signIn.clickAt(at(5), 410, pictureOf);
    signIn.clickAt(at(5), 410, pictureOf);
    CHECK(signIn.name() == "c ");
    sounds = signIn.takeSounds();
    CHECK(sounds.size() == 4 && sounds[0].index == 1286);
    signIn.clickAt(at(4), 410, pictureOf);
    signIn.clickAt(at(4), 410, pictureOf);
    CHECK(signIn.name().empty());
    // With no name, Play asks for one; idle, so do the prompts.
    signIn.advance(1000);
    signIn.clickAt(at(0), 410, pictureOf);
    lines = signIn.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 959 && !signIn.leaving());
    signIn.clickAt(at(6), 410, pictureOf);
    signIn.clickAt(at(7), 410, pictureOf);
    CHECK(signIn.name() == "ab");
    size_t pieces = 0;
    for (const ScenePiece &p : signIn.pieces())
        if (p.from == "text" && p.y == 111) {
            CHECK((p.picture.index == 1808 && p.x == 219) || (p.picture.index == 1809 && p.x == 239));
            ++pieces;
        }
    CHECK(pieces == 2);
    signIn.advance(30000);
    lines = signIn.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 957);
    // A name saved goes on with its save, once Play's line ends; the
    // player before has theirs written first.
    (void)signIn.takeSaves();
    signIn.clickAt(at(0), 410, pictureOf);
    saves = signIn.takeSaves();
    CHECK(saves.size() == 2 && saves[0].what == SaveRequest::kWrite && saves[1].what == SaveRequest::kLoad &&
          saves[1].name == "ab");
    lines = signIn.takeLines();
    CHECK(lines.size() == 1 && lines[0].index == 956 && !signIn.leaving());
    signIn.advance(999);
    CHECK(!signIn.leaving());
    signIn.advance(1);
    CHECK(signIn.leaving() && signIn.leavingTo() == 21u);

    // A new name makes its save and goes to the level screen; the scroll chooses among those saved.
    CHECK(!signIn.open(file, {{"a", 21}, {"b", 22}, {"c", 23}}, false, pictureOf, second, 1));
    CHECK(!signIn.setsMusic());
    const auto on = [&](uint32_t id) {
        for (const ScenePiece &p : signIn.pieces())
            if (p.from == "button " + std::to_string(id))
                return true;
        return false;
    };
    CHECK(!on(2) && on(3));
    signIn.clickAt(at(3), 410, pictureOf);
    CHECK(on(2) && !on(3) && signIn.chosen() == -1);
    signIn.clickAt(180, 205, pictureOf);
    CHECK(signIn.chosen() == 2);
    signIn.clickAt(at(2), 410, pictureOf);
    CHECK(signIn.chosen() == 1);
    // A press on a row chooses it, even the one chosen; a double click,
    // the second press within 500 ms and 4 pixels, plays.
    signIn.clickAt(180, 172, pictureOf);
    signIn.advance(600);
    signIn.clickAt(180, 172, pictureOf);
    signIn.advance(1000);
    CHECK(!signIn.leaving() && signIn.chosen() == 1);
    signIn.clickAt(180, 172, pictureOf);
    signIn.advance(100);
    signIn.clickAt(183, 174, pictureOf);
    signIn.advance(1000);
    CHECK(signIn.leaving() && signIn.leavingTo() == 22u);
    CHECK(!signIn.open(file, {}, false, pictureOf, second, 1));
    (void)signIn.takeNotes();
    (void)signIn.takeSaves();
    signIn.clickAt(at(8), 410, pictureOf);
    signIn.clickAt(at(0), 410, pictureOf);
    saves = signIn.takeSaves();
    CHECK(saves.size() == 2 && saves[1].what == SaveRequest::kMake && saves[1].name == "c");
    signIn.advance(1000);
    CHECK(signIn.leavingTo() == 3u);
}

} // namespace

static const reluva::test::Suite
    kSuite("scoobydoo.unit.scripts",
           {
               {"table", [](const stdfs::path &tmp) { testTable(tmp); }},
               {"references", [](const stdfs::path &tmp) { testReferences(tmp); }},
               {"broken", [](const stdfs::path &tmp) { testBroken(tmp); }},
               {"animation", [](const stdfs::path &tmp) { testAnimation(tmp); }},
               {"broken animation", [](const stdfs::path &tmp) { testBrokenAnimation(tmp); }},
               {"scene", [](const stdfs::path &tmp) { testScene(tmp); }},
               {"scooby waits", [](const stdfs::path &tmp) { testScoobyWaits(tmp); }},
               {"objects", [](const stdfs::path &tmp) { testObjects(tmp); }},
               {"arrivals and exits", [](const stdfs::path &tmp) { testArrivalsAndExits(tmp); }},
               {"places", [](const stdfs::path &tmp) { testPlaces(tmp); }},
               {"logic", [](const stdfs::path &tmp) { testLogic(tmp); }},
               {"clicks", [](const stdfs::path &tmp) { testClicks(tmp); }},
               {"clickables", [](const stdfs::path &tmp) { testClickables(tmp); }},
               {"wrong item", [](const stdfs::path &tmp) { testWrongItem(tmp); }},
               {"help", [](const stdfs::path &tmp) { testHelp(tmp); }},
               {"snack", [](const stdfs::path &tmp) { testSnack(tmp); }},
               {"pyramid snacks", [](const stdfs::path &tmp) { testPyramidSnacks(tmp); }},
               {"object sequences", [](const stdfs::path &tmp) { testObjectSequences(tmp); }},
               {"toolbar", [](const stdfs::path &tmp) { testToolbar(tmp); }},
               {"toolbar slide", [](const stdfs::path &tmp) { testToolbarSlide(tmp); }},
               {"board", [](const stdfs::path &tmp) { testBoard(tmp); }},
               {"diary and map", [](const stdfs::path &tmp) { testDiaryAndMap(tmp); }},
               {"door puzzle", [](const stdfs::path &tmp) { testDoorPuzzle(tmp); }},
               {"bottle game", [](const stdfs::path &tmp) { testBottleGame(tmp); }},
               {"mini computer", [](const stdfs::path &tmp) { testMiniComputer(tmp); }},
               {"rug game", [](const stdfs::path &tmp) { testRugGame(tmp); }},
               {"prize machine", [](const stdfs::path &tmp) { testPrizeMachine(tmp); }},
               {"pulley puzzle", [](const stdfs::path &tmp) { testPulleyPuzzle(tmp); }},
               {"fruit stall", [](const stdfs::path &tmp) { testFruitStall(tmp); }},
               {"menus", [](const stdfs::path &tmp) { testMenus(tmp); }},
               {"pages", [](const stdfs::path &tmp) { testPages(tmp); }},
           });
