// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Storm3D's unit tests: the player's files, its preferences (ARMADA.PRF)
// and progress (shell.set), as the game wrote them under the emulator.

#include "engines/storm3d/formats/preferences.h"
#include "engines/storm3d/formats/program_save.h"
#include "engines/storm3d/formats/saved_game.h"
#include "engines/storm3d/formats/shell_progress.h"

#include "tests/support/test.h"

#include <string>
#include <vector>

using reluva::storm3d::Preferences;
using reluva::storm3d::SavedGame;
using reluva::storm3d::ShellProgress;

namespace {

// After Stereo Sound was turned off and the game quit.
const std::string kWritten = "9404509\r\n2 3 1 6 1 1 0\r\n10 10 10 8 0 1 1\r\nReluva DirectDraw\r\n"
                             "0.5 0.5 5 5 5 4 640 480 16 1 0\r\n0\r\n";

void testPreferences() {
    Preferences p = Preferences::parse(kWritten, "Reluva");
    CHECK(p.text() == kWritten);
    CHECK(p.number(Preferences::kGame, 0) == 2);
    CHECK(p.number(Preferences::kSound, 4) == 0);
    CHECK(p.number(Preferences::kGraphics, 1) == 0.5);
    CHECK(p.number(Preferences::kGraphics, 8) == 16);
    CHECK(p.line(Preferences::kDriver) == "Reluva DirectDraw");
    // Written as the game writes them: a tenth as "0.9", a whole as "10".
    p.setNumber(Preferences::kGame, 2, 0.9);
    p.setNumber(Preferences::kGame, 3, 10);
    CHECK(p.line(Preferences::kGame) == "2 3 0.9 10 1 1 0");
    // A new player's, the driver theirs.
    const Preferences fresh = Preferences::defaults("Reluva");
    CHECK(fresh.line(Preferences::kSound) == "10 10 10 8 1 1 1");
    CHECK(fresh.line(Preferences::kDriver) == "Reluva");
    CHECK(Preferences::parse("1\r\n", "Reluva").line(Preferences::kSound) == fresh.line(Preferences::kSound));
}

// The install's shell.set (80 bytes, "Player"), and one with the
// Federation finished and three Klingon missions open.
void testProgress() {
    std::vector<uint8_t> file(80, 0);
    file[12] = 1;
    for (size_t i = 0; i < 6; ++i)
        file[16 + i] = uint8_t("Player"[i]);
    ShellProgress p;
    CHECK(!p.parse(file));
    CHECK(p.player == "Player" && p.flags[2] == 1 && !p.hasLogin);
    CHECK(p.open(0) && !p.open(1));
    CHECK(p.bytes() == file);
    p.finished[0] = true;
    p.lastMission[1] = 2;
    CHECK(p.open(1) && !p.open(2));
    // A newline byte goes out as CR LF and comes back as one.
    p.lastMission[2] = '\n';
    const std::vector<uint8_t> written = p.bytes();
    CHECK(written.size() == 81 && written[2] == '\r' && written[3] == '\n');
    ShellProgress back;
    CHECK(!back.parse(written));
    CHECK(back.lastMission[2] == '\n' && back.lastMission[1] == 2 && back.finished[0]);
    CHECK(ShellProgress{}.parse(std::vector<uint8_t>(10, 0)));
}

// A mission won: the campaign's next opens, its last finishes it, and the
// Borg's finished opens the finale.
void testProgressWon() {
    ShellProgress p;
    CHECK(!p.open(4));
    p.won(0, 0, 4);
    CHECK(p.lastMission[0] == 1 && !p.finished[0]);
    p.won(0, 0, 4); // one played again opens nothing
    CHECK(p.lastMission[0] == 1);
    p.lastMission[0] = 3;
    p.won(0, 3, 4);
    CHECK(p.finished[0] && p.open(1) && !p.open(4) && p.lastCampaign == 1);
    p.lastMission[3] = 3;
    p.won(3, 3, 4);
    CHECK(p.finished[3] && p.open(4));
}

// A saved game: the program's text head, its description in hex, which
// is all a list reads; Reluva's own after.
void testSavedGame() {
    SavedGame game;
    game.description = "Premonitions Nov 28 03:15:42 PM";
    game.campaign = 0;
    game.mission = 2;
    game.map = "fed5.bzn";
    game.state = {1, 2, 3, 0, 255};
    const std::vector<uint8_t> file = game.bytes();
    const std::string head(file.begin(), file.begin() + 60);
    CHECK(head.rfind("version [1] =\r\n2051\r\nsaveGameDesc = 5072656d", 0) == 0);
    CHECK(SavedGame::descriptionOf(file) == game.description);
    SavedGame back;
    CHECK(!back.parse(file));
    CHECK(back.description == game.description && back.mission == 2 && back.map == "fed5.bzn" &&
          back.state == game.state);
    // The program's own save lists, but isn't Reluva's to load.
    std::string theirs = "version [1] =\r\n2051\r\nsaveGameDesc = 4142\r\nbinarySave [1] =\r\ntrue\r\n";
    const std::vector<uint8_t> original(theirs.begin(), theirs.end());
    CHECK(SavedGame::descriptionOf(original) == std::string("AB"));
    CHECK(back.parse(original));
    CHECK(!SavedGame::descriptionOf(std::vector<uint8_t>{'x', 'y'}));
    CHECK(SavedGame::nextName({}) == "s0.sav");
    CHECK(SavedGame::nextName({"s0.sav", "s7.sav", "s2.sav"}) == "s8.sav");
    CHECK(SavedGame::nextName({"mine.sav"}) == "s1.sav");

    // The program's own, read so far as its settings and objects' headers:
    // each field a type, three bytes, its size and its bytes.
    std::vector<uint8_t> save(original);
    auto field = [&save](uint8_t type, const void *data, uint32_t size) {
        save.push_back(type);
        save.insert(save.end(), 3, 0);
        const auto *n = reinterpret_cast<const uint8_t *>(&size);
        save.insert(save.end(), n, n + 4);
        const auto *d = static_cast<const uint8_t *>(data);
        save.insert(save.end(), d, d + size);
    };
    auto textField = [&field](const std::string &t, uint32_t size) {
        std::vector<char> buffer(size, 0);
        std::copy(t.begin(), t.end(), buffer.begin());
        field(2, buffer.data(), size);
    };
    auto intField = [&field](int32_t v) { field(4, &v, 4); };
    auto floatField = [&field](float v) { field(5, &v, 4); };
    const uint8_t no = 0;
    textField("fed1.bzn", 16);
    field(1, &no, 1); // missionSave: 0, a save
    intField(0);      // campaign
    intField(0);      // mission
    intField(1);      // runType
    textField("", 100);
    for (int k = 0; k < 6; ++k)
        floatField(0);
    field(1, &no, 1);
    for (int k = 0; k < 3; ++k)
        floatField(0);
    textField("mbgstars.sod", 100);
    floatField(107.5f);
    textField("fed1.tt", 128);
    textField("federation", 128);
    intField(1);
    const char odf[8] = {'f', 'e', 'n', 't', 'e'};
    field(7, odf, 8);
    intField(int32_t(0x80000001u));
    const float at[3] = {10, 38.5f, 20};
    field(9, at, 12);
    intField(1);
    textField("Enterprise", 40);
    intField(0x1234); // its address, a pointer
    save[save.size() - 12] = 8;
    const float transform[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 10, 38.5f, 20};
    field(11, transform, 48);
    // One with a moon and nothing else: each part in the program's order,
    // to its tail.
    auto boolField = [&field](bool v) {
        const uint8_t b = v;
        field(1, &b, 1);
    };
    auto blank = [&field](uint8_t type, uint32_t size) {
        const std::vector<uint8_t> zeros(size, 0);
        field(type, zeros.data(), size);
    };
    // The moon's record: a scrap's two, then the game object's.
    intField(0), intField(0);
    field(9, at, 12);
    floatField(0), floatField(1e30f), blank(9, 12), blank(9, 12), blank(9, 12);
    textField("Moon", 32), boolField(false), intField(1), intField(1), boolField(false);
    for (float v : {1.0f, 500.0f, 500.0f, 0.0f, 0.0f, 0.0f})
        floatField(v);
    for (int k = 0; k < 2; ++k)
        blank(0, 4), blank(0, 4), intField(0), blank(8, 4), intField(0);
    blank(8, 4), intField(0), blank(0, 10), boolField(false), intField(0), boolField(false), boolField(false);
    intField(0), boolField(false), boolField(false), boolField(true), boolField(false);
    intField(0), intField(0), floatField(0), intField(0), floatField(0);
    intField(0); // no special flag
    textField("", 64);
    // Nine players, and who sees whose.
    for (int k = 0; k < 9; ++k) {
        floatField(k == 1 ? 2000.0f : 0.0f), floatField(1e6f), intField(400), floatField(4000), floatField(1e4f);
        intField(k), intField(k), blank(0, 36), blank(4, 36), blank(4, 36), blank(5, 36);
    }
    blank(0, 324);
    textField("EmptyMission", 40), blank(8, 4), textField("Federation1S.dsl", 64), textField("Federation1R.drl", 64);
    blank(0, 64), intField(0), boolField(false), floatField(0), boolField(false), textField("", 14);
    intField(0); // areas of interest
    intField(1), blank(0, 4), intField(5), textField("START", 5), intField(1), field(9, at, 12), blank(0, 4);
    floatField(0.01f);
    intField(0), intField(0), intField(0); // shots, explosions, effects
    intField(0), intField(0), intField(0), blank(0, 36), intField(16), intField(16), intField(400);
    intField(128), blank(0, 16), intField(1);
    intField(1), intField(7); // one script, one value
    intField(0);              // no ghosts
    intField(2), boolField(false), intField(0), blank(0, 40), blank(0, 320), textField("F1OB1.txt", 20);
    const reluva::storm3d::Odf::Loader moons = [](std::string_view name, std::string &text) {
        if (name != "fente.odf")
            return reluva::Error::fail("not found");
        text = "classLabel = \"scrap\"\n";
        return reluva::Error::success();
    };
    reluva::storm3d::ProgramSave program;
    CHECK(!program.parse(save, moons));
    CHECK(program.map == "fed1.bzn" && program.mission == 0 && program.clock == 107.5f && program.race == "federation");
    CHECK(program.objects.size() == 1 && program.objects[0].head.odf == "fente" &&
          program.objects[0].classLabel == "scrap" && program.objects[0].maxHealth == 500);
    CHECK(program.players.size() == 9 && program.players[1].dilithium == 2000 && program.scripts == "Federation1S.dsl");
    CHECK(program.paths.size() == 1 && program.paths[0].name == "START" && program.scriptValues.size() == 1);
    CHECK(program.difficulty == 2 && program.objectives == "F1OB1.txt");
    // Written in the program's form: read back the same, and written again the same.
    const std::vector<uint8_t> rewritten = program.write(moons);
    reluva::storm3d::ProgramSave reread;
    CHECK(!reread.parse(rewritten, moons));
    CHECK(reread.map == program.map && reread.clock == program.clock && reread.objects.size() == 1 &&
          reread.objects[0].maxHealth == 500 && reread.objects[0].head.handle == program.objects[0].head.handle);
    CHECK(reread.players.size() == 9 && reread.players[1].dilithium == 2000 && reread.paths.size() == 1 &&
          reread.paths[0].name == "START" && reread.scriptValues.size() == 1 && reread.objectives == "F1OB1.txt");
    CHECK(reread.write(moons) == rewritten);
    // An attack on a point keeps its point and no target: Federation 2's
    // last Son'a, sent at the base, is {1, 5, 0, the base's place}.
    reluva::storm3d::ProgramSave::Process attack;
    attack.command = 5;
    attack.argument = 1;
    attack.destination = {1199.5f, 41.25f, 3291.75f};
    reread.processes = 1;
    reread.processList = {attack};
    reluva::storm3d::ProgramSave pointed;
    CHECK(!pointed.parse(reread.write(moons), moons));
    CHECK(pointed.processList.size() == 1 && pointed.processList[0].command == 5 &&
          pointed.processList[0].argument == 1 && pointed.processList[0].target == 0 &&
          pointed.processList[0].destination == attack.destination);
    // A field short: the program's reader would fail it.
    std::vector<uint8_t> shorter(save.begin(), save.end() - 28);
    CHECK(program.parse(shorter, moons));
}

} // namespace

static const reluva::test::Suite kSuite("storm3d.unit.player",
                                        {
                                            {"preferences", [](const std::filesystem::path &) { testPreferences(); }},
                                            {"progress", [](const std::filesystem::path &) { testProgress(); }},
                                            {"progress won", [](const std::filesystem::path &) { testProgressWon(); }},
                                            {"saved game", [](const std::filesystem::path &) { testSavedGame(); }},
                                        });
