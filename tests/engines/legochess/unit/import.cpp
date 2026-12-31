// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Chess's unit tests: importing the game from a copy of its CD, the
// CD's image, an install, or an install and the CD, on made-up files.

#include "common/stream.h"
#include "engines/legochess/detection.h"
#include "engines/registry.h"

#include "tests/support/installshield_z_writer.h"
#include "tests/support/iso_writer.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <set>

using namespace reluva;
using namespace reluva::legochess;

namespace {

const std::vector<std::string> kArchives = {"pirates.res", "tutorial.res", "western.res"};

// The films on the CD, and the two pictures beside them.
std::vector<std::string> films() {
    std::vector<std::string> out = {"lmi.avi",   "krisalis.avi",       "intro.avi",
                                    "outro.AVI", "Chess Bumper01.bmp", "Chess Bumper02.bmp"};
    for (const char *story : {"Pirates", "Western"})
        for (const char *round : {"L1", "L2", "L3"})
            for (const char *part : {"intro", "win", "lose"})
                out.push_back(std::string(story) + "/Movies/" + round + part + ".AVI");
    return out;
}

// The CD's files: the installer and its two archives, the game's archives,
// its readme and its films.
std::vector<test::IsoEntry> cdFiles() {
    std::vector<test::IsoEntry> out = {
        {"SETUP.EXE", {1}},
        {"main.z", test::makeInstallShieldZ({{"Lego Chess.exe", test::toBytes("the CD's program")},
                                             {"RCBOOK.BOK", test::toBytes("openings")},
                                             {"Graphics/Pointers/Hand.tga", test::toBytes("a hand")}})},
        {"_setup.lib", test::makeInstallShieldZ({{"Text.txt", test::toBytes("its words")}, {"uninst.exe", {2}}})},
        {"readme.txt", test::toBytes("read me")},
    };
    for (const std::string &name : kArchives)
        out.push_back({name, test::toBytes(name)});
    for (const std::string &name : films())
        out.push_back({"intro/" + name, test::toBytes(name)});
    return out;
}

void writeCd(const std::filesystem::path &dir) {
    for (const test::IsoEntry &file : cdFiles())
        test::writeFile(dir / file.path, file.data);
}

// As the installer leaves the game, with the archives or without.
void writeInstall(const std::filesystem::path &dir, bool archives) {
    test::writeFile(dir / "Lego Chess.exe", test::toBytes("the install's program"));
    for (const char *name : {"Text.txt", "RCBOOK.BOK", "readme.txt", "DeIsL1.isu", "Graphics/Pointers/Hand.tga"})
        test::writeFile(dir / name, test::toBytes("installed"));
    if (archives)
        for (const std::string &name : kArchives)
            test::writeFile(dir / name, test::toBytes("installed"));
}

std::set<std::string> plannedFiles(const ImportPlan &plan) {
    std::set<std::string> out;
    for (const ImportPlan::File &f : plan.files)
        CHECK(out.insert(f.to).second);
    return out;
}

// What an import of the whole CD leaves: an install's files, and the films.
std::set<std::string> wholeGame() {
    std::set<std::string> out = {"Lego Chess.exe", "RCBOOK.BOK", "Graphics/Pointers/Hand.tga", "Text.txt",
                                 "readme.txt"};
    out.insert(kArchives.begin(), kArchives.end());
    for (const std::string &name : films())
        out.insert("intro/" + name);
    return out;
}

bool notes(const ImportPlan &plan, const std::string &words) {
    return std::any_of(plan.notes.begin(), plan.notes.end(),
                       [&](const std::string &n) { return n.find(words) != std::string::npos; });
}

std::string contents(const std::filesystem::path &file) {
    std::vector<uint8_t> bytes;
    CHECK(readFile(file, bytes));
    return {bytes.begin(), bytes.end()};
}

// Imports `plan`, and checks what's left is the game with all it plays with.
void checkImported(const ImportPlan &plan, const std::filesystem::path &dir) {
    const MetaEngine *engine = findEngine("legochess");
    CHECK(!runImport(plan, dir, {}));
    const std::vector<DetectedGame> games = engine->detect(dir);
    CHECK(games.size() == 1 && games[0].gameId == kGameId);
    CHECK(engine->missingParts(kGameId, dir, {}).empty());
    CHECK(engine->missingContent(kGameId, dir).empty());
    CHECK(contents(dir / "Text.txt") == "its words" || contents(dir / "Text.txt") == "installed");
}

// The CD alone is the whole game: its installer's archives unpacked, the
// game's archives and the films beside them, and nothing of the installer.
void testFromCd(const std::filesystem::path &tmp) {
    writeCd(tmp / "cd");
    const std::vector<ImportPlan> found = findEngine("legochess")->planImport(tmp / "cd");
    CHECK(found.size() == 1);
    if (found.empty())
        return;
    const ImportPlan &plan = found[0];
    CHECK(plannedFiles(plan) == wholeGame());
    CHECK(plan.incomplete.empty() && plan.notes.size() == 1 && notes(plan, "everything"));
    CHECK(plan.game.gameId == kGameId && plan.game.description.find("unknown release") != std::string::npos);
    CHECK(plan.addPatchLabel.empty() && !plan.addFolderLabel.empty());
    checkImported(plan, tmp / "game");
    CHECK(contents(tmp / "game" / "Lego Chess.exe") == "the CD's program");
    CHECK(contents(tmp / "game" / "Graphics" / "Pointers" / "Hand.tga") == "a hand");
}

// The same from the CD's image, whose names are in capitals.
void testFromImage(const std::filesystem::path &tmp) {
    std::vector<test::IsoEntry> files = cdFiles();
    for (test::IsoEntry &file : files)
        std::transform(file.path.begin(), file.path.end(), file.path.begin(),
                       [](char c) { return c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c; });
    test::writeFile(tmp / "discs" / "chess.iso", test::makeIsoImage(files, "LEGOCHESS"));
    // Another disc beside it is passed over.
    test::writeFile(tmp / "discs" / "another.iso", test::makeIsoImage({{"MAIN.Z", {1, 2, 3}}}, "ANOTHER"));
    const std::vector<ImportPlan> found = findEngine("legochess")->planImport(tmp / "discs");
    CHECK(found.size() == 1);
    if (found.empty())
        return;
    CHECK(found[0].files.size() == wholeGame().size() && found[0].incomplete.empty());
    checkImported(found[0], tmp / "game");
    CHECK(contents(tmp / "game" / "Lego Chess.exe") == "the CD's program");
    CHECK(contents(tmp / "game" / "western.res") == "western.res");
}

// An install that left the archives on the CD can't be played, so it waits
// for the CD; what the install has is kept.
void testInstallThenCd(const std::filesystem::path &tmp) {
    writeInstall(tmp / "install", false);
    writeCd(tmp / "cd");
    const MetaEngine *engine = findEngine("legochess");
    CHECK(engine->missingParts(kGameId, tmp / "install", {}).find("western.res") != std::string::npos);
    std::vector<ImportPlan> found = engine->planImport(tmp / "install");
    CHECK(found.size() == 1);
    if (found.empty())
        return;
    ImportPlan &plan = found[0];
    CHECK(plannedFiles(plan).count("DeIsL1.isu") == 0);
    CHECK(plan.incomplete.find("pirates.res, tutorial.res and western.res") != std::string::npos);
    CHECK(plan.notes.size() == 2 && notes(plan, "films"));

    std::string message;
    CHECK(engine->addToImport(plan, tmp / "cd", message));
    CHECK(plannedFiles(plan) == wholeGame());
    CHECK(plan.incomplete.empty() && plan.notes.size() == 1 && notes(plan, "everything"));
    checkImported(plan, tmp / "game");
    CHECK(contents(tmp / "game" / "Lego Chess.exe") == "the install's program");

    CHECK(!engine->addToImport(plan, tmp / "cd", message) && message.find("already") != std::string::npos);
    std::filesystem::create_directories(tmp / "other");
    CHECK(!engine->addToImport(plan, tmp / "other", message) && message.find("not LEGO Chess") != std::string::npos);
}

// An install with the archives plays, without the films.
void testInstallAlone(const std::filesystem::path &tmp) {
    writeInstall(tmp / "install", true);
    const MetaEngine *engine = findEngine("legochess");
    CHECK(engine->missingParts(kGameId, tmp / "install", {}).empty());
    CHECK(engine->missingContent(kGameId, tmp / "install").find("The films") == 0);
    const std::vector<ImportPlan> found = engine->planImport(tmp / "install");
    CHECK(found.size() == 1 && found[0].incomplete.empty() && notes(found[0], "plays without them"));

    test::writeFile(tmp / "install" / "Intro" / "INTRO.AVI", {1});
    CHECK(engine->missingContent(kGameId, tmp / "install").find("Some of the films") == 0);
    test::checkVerifyGameFiles("legochess", kGameId, tmp / "install", "western.res");
}

// Another game's installer isn't this one's, nor an empty folder.
void testNothing(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("legochess");
    std::filesystem::create_directories(tmp / "other");
    CHECK(engine->planImport(tmp / "other").empty());
    test::writeFile(tmp / "other" / "main.z", test::makeInstallShieldZ({{"Other.exe", {1}}}));
    test::writeFile(tmp / "other" / "western.res", {1});
    CHECK(engine->planImport(tmp / "other").empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("legochess.unit.import",
           {
               {"from the CD", [](const std::filesystem::path &tmp) { testFromCd(tmp); }},
               {"from the CD's image", [](const std::filesystem::path &tmp) { testFromImage(tmp); }},
               {"install, then the CD", [](const std::filesystem::path &tmp) { testInstallThenCd(tmp); }},
               {"install alone", [](const std::filesystem::path &tmp) { testInstallAlone(tmp); }},
               {"nothing", [](const std::filesystem::path &tmp) { testNothing(tmp); }},
           });
