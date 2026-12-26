// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// TerraGlyph's unit tests: the language file and object.ini, on text
// written here.
//
//   reluva-tests terraglyph.unit.text

#include "engines/terraglyph/formats/objects.h"
#include "engines/terraglyph/formats/strings.h"

#include "tests/support/test.h"

#include <string>

using namespace reluva;
using namespace reluva::terraglyph;

namespace {

// The file's own example: comments, a number with spaces round it, and
// lines trimmed.
void testMessages() {
    const std::string text = "^ a comment before any message\r\n"
                             "stray text\r\n"
                             "[    34    ] This is\r\n"
                             "       a test                  ^ hey I got the word test here !!!\r\n"
                             "       Message.\r\n"
                             "^\r\n"
                             "\r\n"
                             "[0001]\t^ the caption\r\n"
                             "\r\n"
                             "Scooby\r\n";
    const auto messages = parseLanguageFile(text);
    CHECK(messages.size() == 2);
    CHECK(messages.at(34) == "This is\na test\nMessage.");
    CHECK(messages.at(1) == "Scooby");
}

// An empty line inside a message is kept; the last message ends with the file.
void testMessageLines() {
    const auto messages = parseLanguageFile("[10]\none\n\ntwo\n[11]last");
    CHECK(messages.at(10) == "one\n\ntwo");
    CHECK(messages.at(11) == "last");
    CHECK(parseLanguageFile("[12").empty());
}

void testObjects() {
    ObjectIni ini;
    ini.load("[OBJ_DOOR]\r\n"
             "ID=exitobject\r\n"
             "destinationroom = ROOM_P04_Town\r\n"
             "movie=-1\r\n"
             "Movie=7\r\n"
             "\r\n"
             "; a comment\r\n"
             "[OBJ_TOKENS]\r\n"
             "ID=SimpleObject\r\n"
             "not a key\r\n"
             "[obj_door]\r\n"
             "scene=Town.110B_\r\n"
             "[OBJ_ODD]\r\n"
             "ID=otherobject\r\n");
    CHECK(ini.sections().size() == 3);
    CHECK(ini.kind("OBJ_DOOR") == ObjectKind::kExit);
    CHECK(ini.kind("obj_tokens") == ObjectKind::kSimple);
    CHECK(ini.kind("OBJ_ODD") == ObjectKind::kUnknown);
    CHECK(ini.kind("OBJ_NONE") == ObjectKind::kUnknown);
    CHECK(ini.get("OBJ_DOOR", "DestinationRoom") == "ROOM_P04_Town");
    // The first of a key given twice; a section given twice adds to the first.
    CHECK(ini.get("OBJ_DOOR", "movie") == "-1");
    CHECK(ini.get("OBJ_DOOR", "scene") == "Town.110B_");
    CHECK(ini.get("OBJ_DOOR", "velma", "none") == "none");
    CHECK(ini.find("OBJ_TOKENS")->keys.size() == 1);
    CHECK(std::string(objectKindName(ObjectKind::kInventory)) == "inventoryobject");
}

} // namespace

static const reluva::test::Suite
    kSuite("terraglyph.unit.text", {
                                       {"messages", [](const std::filesystem::path &) { testMessages(); }},
                                       {"message lines", [](const std::filesystem::path &) { testMessageLines(); }},
                                       {"objects", [](const std::filesystem::path &) { testObjects(); }},
                                   });
