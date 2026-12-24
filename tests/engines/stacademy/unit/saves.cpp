// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The saved games the launcher lists (game/saves.h), on saves made here.

#include "common/stream.h"
#include "engines/registry.h"
#include "engines/stacademy/game/saves.h"
#include "tests/support/test.h"

#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stacademy;

namespace {

void number(std::vector<uint8_t> &out, uint32_t value, int size) {
    for (int i = 0; i < size; ++i)
        out.push_back(uint8_t(value >> (8 * i)));
}

void text(std::vector<uint8_t> &out, const std::string &s) {
    number(out, uint32_t(s.size() + 1), 4);
    out.insert(out.end(), s.begin(), s.end());
    out.push_back(0);
}

// Three variables: a number, a text and one with a fraction.
std::vector<uint8_t> save() {
    std::vector<uint8_t> out;
    number(out, 3, 4);
    number(out, 21, 4);
    number(out, 0xc001, 2);
    number(out, 6, 4);
    text(out, "currentNode");
    text(out, "scripts\\mainmenu.int");
    number(out, 32, 4);
    number(out, 0x9801, 2);
    text(out, "Brady");
    text(out, "engineer");
    text(out, "scripts\\mainmenu.int");
    number(out, 37, 4);
    number(out, 0xa001, 2);
    number(out, 0x3f800000, 4);
    text(out, "range");
    text(out, "scripts\\mainmenu.int");
    return out;
}

void testSave(const std::filesystem::path &) {
    const std::vector<uint8_t> whole = save();
    CHECK(isSave(whole));
    for (size_t size = 0; size < whole.size(); ++size)
        CHECK(!isSave({whole.begin(), whole.begin() + std::ptrdiff_t(size)}));
    std::vector<uint8_t> other = whole;
    other.push_back(0);
    CHECK(!isSave(other));
    other = whole;
    other[8] = 2; // a kind there isn't
    CHECK(!isSave(other));
    CHECK(!isSave({0, 0, 0, 0}));
}

void testVariables(const std::filesystem::path &) {
    std::vector<SavedVariable> variables;
    CHECK(readSave(save(), variables) && variables.size() == 3);
    if (variables.size() != 3)
        return;
    CHECK(variables[0].name == "currentNode" && variables[0].script == "scripts\\mainmenu.int");
    CHECK(variables[0].value() == "6" && variables[1].value() == "Brady" && variables[2].value() == "1");
    CHECK(writeSave(variables) == save());

    CHECK(variables[0].setValue("-2") && variables[1].setValue("Scott") && variables[2].setValue("0.5"));
    for (const char *const wrong : {"", "2x", "0.5", "99999999999"})
        CHECK(!variables[0].setValue(wrong));
    std::vector<SavedVariable> changed;
    CHECK(readSave(writeSave(variables), changed) && changed.size() == 3);
    CHECK(changed[0].value() == "-2" && changed[1].value() == "Scott" && changed[2].value() == "0.5");
}

void testList(const std::filesystem::path &tmp) {
    CHECK(savedMissions({}).empty() && savedMissions(tmp / "none").empty());
    const auto folder = tmp / "savegame";
    std::filesystem::create_directories(folder);
    const std::string list = "0:-------empty-------\r\n1:Before Klinzhai: 2\r\n2:gone\r\n3:cut\r\n12:Two Digits\r\n"
                             "99:new game's\r\nnot a line\r\nx:y\r\n";
    CHECK(writeFile(folder / "savegame.sav", {list.begin(), list.end()}));
    CHECK(writeFile(folder / "saveg00.sav", save()));
    CHECK(writeFile(folder / "saveg01.sav", save()));
    CHECK(writeFile(folder / "saveg03.sav", {3, 0, 0, 0}));
    CHECK(writeFile(folder / "SAVEG12.SAV", save()));
    CHECK(writeFile(folder / "saveg99.sav", save()));
    const auto saves = savedMissions(tmp);
    CHECK(saves.size() == 2);
    if (saves.size() != 2)
        return;
    CHECK(saves[0].slot == 1 && saves[0].name == "Before Klinzhai: 2");
    CHECK(saves[1].slot == 12 && saves[1].name == "Two Digits");

    // As the launcher sees them.
    const MetaEngine *engine = findEngine("stacademy");
    if (!engine)
        return test::fail("stacademy isn't registered");
    GameTarget target;
    target.gameId = "stacademy";
    target.savePath = tmp;
    const auto listed = engine->savedGames(target);
    CHECK(listed.size() == 2 && listed[0].id == "1" && listed[1].id == "12" && listed[0].modified > 0);
}

} // namespace

static const reluva::test::Suite
    kSuite("stacademy.unit.saves", {{"a save", testSave}, {"its variables", testVariables}, {"the list", testList}});
