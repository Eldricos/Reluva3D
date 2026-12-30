// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimAnt's databases (T50): their records read, unpacked and written
// again as the game reads them, and the words in its lists, texts and
// menus.
//
//   reluva-tests simant.unit.database

#include "engines/simant/database.h"
#include "tests/support/content_fixture.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::simant;
using namespace reluva::test;

namespace {

using Bytes = std::vector<uint8_t>;

void put(Bytes &out, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i)
        out.push_back(uint8_t(v >> (8 * i)));
}

// A database as the game's are laid out, of records given as their bytes
// in the file: an index, and its records after a header.
void database(const std::vector<std::pair<uint8_t, Bytes>> &records, Bytes &index, Bytes &data) {
    index.assign(20, 0);
    index[0] = uint8_t(records.size());
    data.clear();
    put(data, 0x12345678, 4);
    put(data, uint32_t(records.size()), 2);
    put(data, 0, 8);
    uint16_t id = 100;
    for (const auto &[flags, body] : records) {
        put(index, uint32_t(data.size() - 14), 4);
        put(index, id++, 2);
        index.push_back(4);
        index.push_back(flags);
        put(data, 0x12345678, 4);
        put(data, 0, 2);
        put(data, uint32_t(body.size()), 4);
        data.insert(data.end(), body.begin(), body.end());
    }
    data[6] = uint8_t(data.size() - 14);
}

// A packed record: "ab", then 4 bytes from the ring's start, which are
// spaces before anything is written there, then "ab" again from where it
// was written, at 0xfee.
const Bytes kPacked = {8, 0, 0x03, 'a', 'b', 0x00, 0x01, 0xee, 0xf0};

void testRead(const std::filesystem::path &) {
    Bytes index;
    Bytes data;
    database({{0, {'h', 'i'}}, {1, kPacked}}, index, data);
    std::vector<DatabaseRecord> records;
    CHECK(succeeded(readDatabase(index, data, records)));
    CHECK(records.size() == 2);
    if (records.size() == 2) {
        CHECK(records[0].id == 100 && records[0].kind == 4 && records[0].data == Bytes({'h', 'i'}));
        CHECK(records[1].id == 101 && records[1].flags == 1 &&
              records[1].data == Bytes({'a', 'b', ' ', ' ', ' ', ' ', 'a', 'b'}));
    }

    // Written again, it reads the same; a stored record is as it was.
    Bytes index2;
    Bytes data2;
    writeDatabase(records, index2, data2);
    std::vector<DatabaseRecord> again;
    CHECK(succeeded(readDatabase(index2, data2, again)) && again == records);
    CHECK(Bytes(data2.begin() + 10, data2.begin() + 26) == Bytes(data.begin() + 10, data.begin() + 26));
    CHECK(index2.size() == index.size() && data2[6] == data2.size() - 14);

    // Cut short, in the wrong place, or not a database at all.
    CHECK(readDatabase(index, Bytes(data.begin(), data.end() - 1), records));
    CHECK(readDatabase(Bytes(index.begin(), index.end() - 1), data, records));
    Bytes moved = index;
    moved[20] = 1;
    CHECK(readDatabase(moved, data, records));
    Bytes other = data;
    other[0] = 0;
    CHECK(readDatabase(index, other, records));
    database({{1, {9, 0, 0xff, 'a'}}}, index, data);
    CHECK(readDatabase(index, data, records));
}

void testWords(const std::filesystem::path &) {
    // A list: a count from its highest byte, then each string after its length.
    const Bytes list = {0, 2, 3, 'Y', 'a', 'r', 1, 'B', 0xee};
    std::vector<std::string> strings;
    CHECK(succeeded(readStringList(list, strings)) && strings == std::vector<std::string>({"Yar", "B"}));
    Bytes out;
    CHECK(succeeded(writeStringList(list, {"Garden", ""}, out)));
    CHECK(out == Bytes({0, 2, 6, 'G', 'a', 'r', 'd', 'e', 'n', 0, 0xee}));
    CHECK(writeStringList(list, {"one"}, out));
    CHECK(writeStringList(list, {std::string(256, 'a'), ""}, out));
    CHECK(readStringList({0, 3, 1, 'a'}, strings));

    // A text: its words to its 0, what follows kept.
    CHECK(readText({'A', 'n', 't', 0, 7}) == "Ant" && readText({'A'}) == "A");
    CHECK(writeText({'A', 'n', 't', 0, 7}, "Ameise") == Bytes({'A', 'm', 'e', 'i', 's', 'e', 0, 7}));
    CHECK(writeText({'A'}, "Fourmi") == Bytes({'F', 'o', 'u', 'r', 'm', 'i', 0}));

    // Menus: a list of two lists, then their words.
    Bytes menus;
    put(menus, 12, 4);
    put(menus, 24, 4);
    put(menus, 0, 4);
    put(menus, 32, 4);
    put(menus, 0, 4);
    put(menus, 0, 4);
    put(menus, 35, 4);
    put(menus, 0, 4);
    for (const char *s : {"&F", "&N\tCtrl+N"})
        menus.insert(menus.end(), s, s + std::char_traits<char>::length(s) + 1);
    CHECK(succeeded(readMenus(menus, strings)) && strings == std::vector<std::string>({"&F", "&N\tCtrl+N"}));
    CHECK(succeeded(writeMenus(menus, {"&Datei", "&Neu\tCtrl+N"}, out)));
    CHECK(succeeded(readMenus(out, strings)) && strings == std::vector<std::string>({"&Datei", "&Neu\tCtrl+N"}));
    CHECK(out[12] == 32 && out[24] == 39);
    CHECK(writeMenus(menus, {"one"}, out));
    Bytes lost = menus;
    lost[24] = 36;
    CHECK(readMenus(lost, strings));
    CHECK(readMenus(Bytes(menus.begin(), menus.end() - 1), strings));
}

} // namespace

static const reluva::test::Suite kSuite("simant.unit.database", {{"read", testRead}, {"words", testWords}});
