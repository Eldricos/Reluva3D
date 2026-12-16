// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo's unit tests: the script file's table of classes and
// entries, its references and its animations, on files built here.
//
//   reluva-tests scoobydoo.unit.scripts

#include "common/stream.h"
#include "engines/scoobydoo/formats/scripts.h"

#include "tests/support/test.h"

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
    t.out.resize(t.out.size() - poolCut);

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

} // namespace

static const reluva::test::Suite
    kSuite("scoobydoo.unit.scripts", {
                                         {"table", [](const stdfs::path &tmp) { testTable(tmp); }},
                                         {"references", [](const stdfs::path &tmp) { testReferences(tmp); }},
                                         {"broken", [](const stdfs::path &tmp) { testBroken(tmp); }},
                                         {"animation", [](const stdfs::path &tmp) { testAnimation(tmp); }},
                                         {"broken animation", [](const stdfs::path &tmp) { testBrokenAnimation(tmp); }},
                                     });
