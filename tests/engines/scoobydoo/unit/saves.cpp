// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo's unit tests: a saved game read from bytes built here and
// written back, a new player's, and Scooby.ini written for the program.
//
//   reluva-tests scoobydoo.unit.saves

#include "engines/scoobydoo/formats/saves.h"
#include "engines/scoobydoo/host/preferences.h"

#include "common/stream.h"
#include "tests/support/test.h"

#include <string>

using namespace reluva;
using namespace reluva::scoobydoo;

namespace {

namespace stdfs = std::filesystem;

void put32(std::vector<uint8_t> &out, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out.push_back(uint8_t(v >> (8 * i)));
}

// A save as the program writes one: "fred 2" with a flag, three Snacks in
// the town, the culprit Starry, an item, two scenes seen and a hieroglyph.
std::vector<uint8_t> save() {
    std::vector<uint8_t> out;
    put32(out, 6);
    put32(out, 6);
    for (const uint16_t code : {11, 23, 10, 9, 42, 34}) {
        out.push_back(uint8_t(code));
        out.push_back(uint8_t(code >> 8));
    }
    put32(out, 91);
    for (int i = 0; i < 91; ++i)
        out.push_back(i == 5);
    put32(out, 26);
    for (int i = 0; i < 26; ++i)
        put32(out, i == kSnacks ? 3 : i == kScene ? 21 : i == kCulprit ? 1 : i == kMusicVolume ? 921 : 0);
    put32(out, 1);
    put32(out, 7);
    put32(out, 52);
    for (int i = 0; i < 52; ++i)
        out.push_back(i == 12 || i == 21);
    put32(out, 0);
    put32(out, 0xdeaddead);
    put32(out, 5);
    put32(out, 1566);
    for (int i = 0; i < 4; ++i)
        put32(out, 0xffffffff);
    return out;
}

void testRead(const stdfs::path &) {
    SavedGame s;
    CHECK(!readSavedGame(save(), s));
    CHECK(s.name == "fred 2");
    CHECK(s.flags.size() == 91 && s.flags[5] == 1 && s.flags[4] == 0);
    CHECK(s.variables.size() == 26 && s.variables[kSnacks] == 3 && s.variables[kMusicVolume] == 921);
    CHECK(std::string(sceneName(s.variables[kScene])) == "SCENE_TOWN");
    CHECK(std::string(suspectName(s.variables[kCulprit])) == "SUSPECT_STARRY");
    CHECK(s.items == std::vector<uint32_t>{7});
    CHECK(s.scenesSeen.size() == 52 && s.scenesSeen[12] == 1 && s.scenesSeen[13] == 0);
    CHECK(s.others.empty());
    CHECK(s.hieroglyphs.size() == 5 && s.hieroglyphs[0] == 1566 && s.hieroglyphs[1] == -1);
    // Scene 30 has no name in the program, nor anything past 51.
    CHECK(std::string(sceneName(30)).empty() && std::string(sceneName(52)).empty());
    CHECK(std::string(levelName(2)) == "LEVEL_SPOOKTACULAR");
}

void testBad(const stdfs::path &) {
    SavedGame s;
    // Another version; cut short; a byte left over.
    std::vector<uint8_t> b = save();
    b[0] = 5;
    CHECK(readSavedGame(b, s));
    b = save();
    b.pop_back();
    CHECK(readSavedGame(b, s));
    b = save();
    b.push_back(0);
    CHECK(readSavedGame(b, s));
    // More items than the program keeps (at 4 + 4 + 12 + 4 + 91 + 4 + 104).
    b = save();
    b[223] = 5;
    CHECK(readSavedGame(b, s));
    // A letter the program has no number for.
    b = save();
    b[8] = 43;
    CHECK(readSavedGame(b, s));
    // The end mark (before the hieroglyphs' 24 bytes) changed.
    b = save();
    b[b.size() - 28] = 0;
    CHECK(readSavedGame(b, s));
}

void testWrite(const stdfs::path &) {
    SavedGame s;
    CHECK(!readSavedGame(save(), s));
    std::vector<uint8_t> out;
    CHECK(!writeSavedGame(s, out));
    CHECK(out == save());
    // A name or a list the program wouldn't read back.
    SavedGame bad = s;
    bad.name = "Fred";
    CHECK(writeSavedGame(bad, out));
    CHECK(out.empty());
    bad = s;
    bad.name = "abcdefghijk";
    CHECK(writeSavedGame(bad, out));
    bad = s;
    bad.items = {1, 2, 3, 4, 5};
    CHECK(writeSavedGame(bad, out));
}

void testNew(const stdfs::path &) {
    // 303 bytes and 2 for each letter, as the program's for "fred".
    const SavedGame fred = newSavedGame("fred");
    std::vector<uint8_t> out;
    CHECK(!writeSavedGame(fred, out));
    CHECK(out.size() == 311);
    SavedGame back;
    CHECK(!readSavedGame(out, back));
    CHECK(back.name == "fred" && back.flags.size() == 91 && back.scenesSeen.size() == 52);
    CHECK(back.variables.size() == 26 && back.variables[kSnacks] == 1 && back.variables[kScene] == 12);
    CHECK(back.variables[kMusicVolume] == 921 && back.variables[kDialogVolume] == 1024 &&
          back.variables[kEffectsVolume] == 1024 && back.variables[kLevel] == 0);
    CHECK(back.items.empty() && back.others.empty());
    CHECK(back.hieroglyphs == std::vector<int32_t>(5, -1));
}

void testPreferences(const stdfs::path &tmp) {
    const stdfs::path ini = tmp / "Scooby.ini";
    CHECK(!writePreferences(tmp, {{"Culprit", "SUSPECT_JOSEPH"}, {"StartingScene", ""}}));
    std::vector<uint8_t> text;
    CHECK(readFile(ini, text));
    CHECK(std::string(text.begin(), text.end()) == "[Preferences]\r\nCulprit=SUSPECT_JOSEPH\r\n");
    // Nothing set takes it away.
    CHECK(!writePreferences(tmp, {{"Culprit", ""}}));
    CHECK(!stdfs::exists(ini));
    CHECK(!writePreferences(tmp, {}));
}

} // namespace

static const reluva::test::Suite kSuite("scoobydoo.unit.saves",
                                        {
                                            {"read", [](const stdfs::path &tmp) { testRead(tmp); }},
                                            {"bad", [](const stdfs::path &tmp) { testBad(tmp); }},
                                            {"write", [](const stdfs::path &tmp) { testWrite(tmp); }},
                                            {"new", [](const stdfs::path &tmp) { testNew(tmp); }},
                                            {"preferences", [](const stdfs::path &tmp) { testPreferences(tmp); }},
                                        });
