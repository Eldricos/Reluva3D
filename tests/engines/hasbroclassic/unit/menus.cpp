// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hasbro Classic Games' unit tests: the card games' menus and texts
// (formats/menus.h, formats/texts.h), from scripts made here.

#include "engines/hasbroclassic/formats/menus.h"
#include "engines/hasbroclassic/formats/texts.h"

#include "tests/support/test.h"

#include <string>

using namespace reluva;
using namespace reluva::hasbroclassic;

namespace {

const std::string kMain = "# a remark\r\ncursors.obj\r\nback.obj\r\n\r\nBACKGROUND COLOR: 0\r\nFONT:1\r\n"
                          "Small\r\nLarge\r\n$ one.inc\r\n~\r\n";
const std::string kMenu = "MENUID : 200,2\nTYPE: 1\nMOVEABLE: 0\nACTIVE: 0\nSPRITEID: 7\nACCELERATOR: 0\n"
                          "DRAW TYPE: 0\nSHARE: -1\nX-CORD: -1\nY-CORD: -1\nDESC: a menu\n";
const std::string kPart = "\n; a remark\nSUBMENUID: 3\nTYPE: 50\nFONTTYPE: 2\nACTIVE: 1\nSPRITEID: 5, 8,-1\n"
                          "ACCELERATOR: 0\nDRAW TYPE: 0\nSHARE: 4\nSOUNDTYPE: 6\nDESC: Time: now\n";

Error readWith(const std::string &included, MenuScript &script) {
    return readMenuScript(
        kMain,
        [&](const std::string &name, std::string &text) {
            text = included;
            return name == "one.inc";
        },
        script);
}

void testMenus() {
    MenuScript s;
    CHECK(!readWith(kMenu + kPart + kPart + "*\n" + kMenu + "*\n~\nafter the end", s));
    CHECK(s.pictureFiles.size() == 2 && s.pictureFiles[1] == "back.obj");
    CHECK(s.fonts.size() == 2 && s.fonts[0] == "Small");
    CHECK(s.menus.size() == 2);
    if (s.menus.size() != 2)
        return;
    const Menu &m = s.menus[0];
    CHECK(m.file == "one.inc" && m.id == 200 && m.area == 2 && m.type == 1 && m.picture == 7 && m.text == "a menu");
    CHECK(m.parts.size() == 2 && s.menus[1].parts.empty());
    const MenuPart &p = m.parts[1];
    CHECK(p.id == 3 && p.type == 50 && p.font == 2 && p.active && p.share == 4 && p.sound == 6);
    CHECK((p.pictures == std::vector<int>{5, 8, -1}));
    CHECK(p.text == "Time: now");
}

void testBadMenus() {
    MenuScript s;
    CHECK(readWith(kMenu + kPart, s));               // no end
    CHECK(readWith(kMenu + "SUBMENUID: 3\n~\n", s)); // a part cut short
    CHECK(readWith("MENUID: 1\n", s));               // a menu cut short
    CHECK(readWith("not a field\n~\n", s));
    CHECK(s.menus.empty());
    const auto none = [](const std::string &, std::string &) { return false; };
    CHECK(readMenuScript(kMain, none, s)); // the file taken in isn't there
    CHECK(readMenuScript("cursors.obj\n", none, s));
}

void testPictureFiles() {
    Menu m;
    m.area = 2;
    CHECK(menuPictureFile(m) == "selectcard.obj");
    m.area = 8;
    m.file = "RUMMY.INC";
    CHECK(menuPictureFile(m) == "Rummy.obj");
    m.file = "other.inc";
    CHECK(menuPictureFile(m).empty());
    m.area = 99;
    CHECK(menuPictureFile(m).empty());
}

void testTexts() {
    const std::vector<std::string> lines = readTextLines("\r\nOne\r\n\r\nTwo\r\n~ and after\r\nThree");
    CHECK((lines == std::vector<std::string>{"", "One", "", "Two"}));
}

void testCharacterSounds() {
    const auto sounds =
        readCharacterSounds("# character,expression,sound\n1,2,86\n11,1,5\n1,13,5\n1,1,0\n10,12,3\n~\n2,2,2");
    CHECK(sounds.size() == 2);
    CHECK(sounds[0].character == 1 && sounds[0].expression == 2 && sounds[0].sound == 86);
    CHECK(sounds[1].character == 10 && sounds[1].expression == 12);
}

} // namespace

static const test::Suite kSuite("hasbroclassic.unit.menus",
                                {
                                    {"menus", [](const std::filesystem::path &) { testMenus(); }},
                                    {"bad menus", [](const std::filesystem::path &) { testBadMenus(); }},
                                    {"picture files", [](const std::filesystem::path &) { testPictureFiles(); }},
                                    {"texts", [](const std::filesystem::path &) { testTexts(); }},
                                    {"character sounds", [](const std::filesystem::path &) { testCharacterSounds(); }},
                                });
