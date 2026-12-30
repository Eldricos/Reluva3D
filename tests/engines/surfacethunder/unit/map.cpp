// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Battleship: Surface Thunder's unit tests: .gmb maps and .geo grids,
// made up as docs/engines/surfacethunder/formats/gmb.md and geo.md lay
// them out.

#include "engines/surfacethunder/formats/map.h"

#include "common/bytes.h"
#include "tests/support/test.h"

#include <cstring>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::surfacethunder;

namespace {

void putFloat(uint8_t *p, float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    writeLE32(p, v);
}

void addRecord(std::vector<uint8_t> &b, uint32_t kind, const std::vector<uint8_t> &data) {
    const size_t at = b.size();
    b.resize(at + 8);
    writeLE32(b.data() + at, kind);
    writeLE32(b.data() + at + 4, uint32_t(data.size()));
    b.insert(b.end(), data.begin(), data.end());
}

std::vector<uint8_t> words(std::initializer_list<uint32_t> values) {
    std::vector<uint8_t> out(values.size() * 4);
    size_t i = 0;
    for (uint32_t v : values)
        writeLE32(out.data() + 4 * i++, v);
    return out;
}

std::vector<uint8_t> withText(std::vector<uint8_t> head, const std::string &text) {
    head.insert(head.end(), text.begin(), text.end());
    return head;
}

std::vector<uint8_t> place(float x, float z, uint32_t sort, uint32_t templ, uint32_t group, uint32_t id) {
    std::vector<uint8_t> d = words({0, 0, 0, sort, templ, group, id});
    putFloat(d.data(), x);
    putFloat(d.data() + 8, z);
    return d;
}

// A map of a ship with a heading and a script, a waypoint and a trigger.
std::vector<uint8_t> makeMap() {
    std::vector<uint8_t> b = words({0, 0x28, 0xabcdef63, 0x10000000, 0, 7, 10, 0, 0, 1, 1, 0});
    addRecord(b, 1, place(10, -20, 1, 307, 4, 5));
    std::vector<uint8_t> heading(4);
    putFloat(heading.data(), 90);
    addRecord(b, 6, heading);
    addRecord(b, 13, withText(words({0}), "MR1LRopen"));
    addRecord(b, 1, place(0, 0, 0, 1, 7, 8));
    addRecord(b, 3, words({2}));
    std::vector<uint8_t> box(8);
    putFloat(box.data(), 4);
    putFloat(box.data() + 4, 3);
    addRecord(b, 1, place(1, 1, 3, 0, 7, 9));
    addRecord(b, 4, withText(box, "Gateclose67"));
    writeLE32(b.data() + 0x10, uint32_t(b.size()));
    return b;
}

void testMap() {
    MapFile map;
    CHECK(!parseMap(makeMap(), map));
    CHECK(map.records.size() == 7 && map.placements.size() == 3 && map.templates.empty());
    CHECK(map.counts.size() == 6 && map.counts[0] == 10 && map.script.empty());
    const MapFile::Placement &ship = map.placements[0];
    CHECK(ship.position[0] == 10 && ship.position[2] == -20 && ship.sort == 1 && ship.templateId == 307);
    CHECK(ship.group == 4 && ship.id == 5 && ship.heading == 90.0f && ship.script == "MR1LRopen");
    CHECK(ship.records.size() == 2);
    CHECK(map.placements[1].order == 2u && !map.placements[1].heading);
    const MapFile::Placement &trigger = map.placements[2];
    CHECK(trigger.box && (*trigger.box)[0] == 4 && (*trigger.box)[1] == 3 && trigger.script == "Gateclose67");
}

// A library: templates, each with its model.
void testLibrary() {
    std::vector<uint8_t> b = words({0, 0x14, 0xabcdef63, 0x10000000, 0, 2, 1});
    addRecord(b, 14, words({12}));
    addRecord(b, 5, withText(words({1, 2, 25000, 16}), "Battleship2.npf"));
    writeLE32(b.data() + 0x10, uint32_t(b.size()));
    MapFile map;
    CHECK(!parseMap(b, map));
    CHECK(map.templates.size() == 1 && map.templates[0].id == 12 && map.templates[0].model == "Battleship2.npf");
}

// Another mark, a record past the end, the wrong count: refused.
void testDamaged() {
    MapFile map;
    const std::vector<uint8_t> good = makeMap();
    std::vector<uint8_t> mark = good;
    mark[8] ^= 1;
    CHECK(parseMap(mark, map));
    CHECK(parseMap(std::vector<uint8_t>(good.begin(), good.end() - 1), map));
    std::vector<uint8_t> count = good;
    writeLE32(count.data() + 0x14, 8);
    CHECK(parseMap(count, map));
}

void testGrid() {
    std::vector<uint8_t> b(0x41c + 2 * 3 * 8, 0);
    writeLE32(b.data() + 4, 0xff5432dd);
    writeLE16(b.data() + 0xc, 0x100);
    writeLE16(b.data() + 0x10, 2);
    writeLE16(b.data() + 0x12, 3);
    writeLE32(b.data() + 0x418, 0x41c);
    writeLE32(b.data() + 0x41c + 8 * 5, 0x5000 | 17);
    putFloat(b.data() + 0x41c + 8 * 5 + 4, -3);
    Grid grid;
    CHECK(!parseGrid(b, grid));
    CHECK(grid.w == 2 && grid.h == 3 && grid.tiles[5].kind == 17 && grid.tiles[5].turn == 1 && grid.tiles[5].mirrored);
    CHECK(grid.tiles[5].height == -3);
    CHECK(parseGrid(std::vector<uint8_t>(b.begin(), b.end() - 1), grid));
}

} // namespace

static const reluva::test::Suite kSuite("surfacethunder.unit.map",
                                        {
                                            {"map", [](const std::filesystem::path &) { testMap(); }},
                                            {"library", [](const std::filesystem::path &) { testLibrary(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                            {"grid", [](const std::filesystem::path &) { testGrid(); }},
                                        });
