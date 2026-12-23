// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Sith's unit tests: recognising Jedi Knight's and Mysteries of the Sith's
// installs.
//
//   reluva-tests sith.unit.detection

#include "engines/registry.h"
#include "engines/sith/games.h"

#include "tests/engines/sith/fixtures.h"
#include "tests/support/test.h"

#include <map>
#include <string>

using namespace reluva;
using namespace reluva::sith;
using namespace reluva::sith::testing;

namespace {

void testRegistered() {
    const MetaEngine *engine = findEngine("sith");
    CHECK(engine != nullptr);
    CHECK(findGame("jk") != nullptr);
    const GameInfo *mots = findGame("mots");
    CHECK(mots && std::string(mots->program) == "JKM.EXE");
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const stdfs::path &tmp) {
    const MetaEngine *engine = findEngine("sith");
    CHECK(engine && engine->detect(tmp).empty());
}

// The files are there but aren't the known release's: only the fallback
// table knows them.
void testUnknownRelease(const stdfs::path &tmp) {
    const stdfs::path install = tmp / "Jedi Knight";
    makeInstall(install);
    CHECK(detectFromTable("sith", detectionTable(), install).empty());
    const std::vector<DetectedGame> found = findEngine("sith")->detect(install);
    CHECK(found.size() == 1);
    if (!found.empty()) {
        CHECK(found[0].engineId == "sith");
        CHECK(found[0].gameId == "jk");
        CHECK(found[0].description == "Jedi Knight: Dark Forces II (unknown release)");
    }
}

// Mysteries of the Sith by its own program and archives.
void testMots(const stdfs::path &tmp) {
    const stdfs::path install = tmp / "Mysteries of the Sith";
    makeMotsInstall(install);
    const std::vector<DetectedGame> found = sith::detectGames(install);
    CHECK(found.size() == 1 && found[0].gameId == "mots" &&
          found[0].description == "Jedi Knight: Mysteries of the Sith (unknown release)");
    CHECK(gameInstalled(install) == findGame("mots"));
    CHECK(gameInstalled(tmp) == nullptr);
}

// Names are matched whatever their case, as on Windows.
void testNamesCase(const stdfs::path &tmp) {
    const stdfs::path install = tmp / "jk";
    touch(install / "jk.exe");
    touch(install / "RESOURCE/RES2.GOB");
    touch(install / "episode/jk1.gob");
    CHECK(sith::detectGames(install).size() == 1);
}

// Without its single-player episode it isn't the game; a CD isn't an
// install (its files are under GAMEDATA).
void testNotTheGame(const stdfs::path &tmp) {
    const stdfs::path install = tmp / "partial";
    touch(install / "JK.EXE");
    touch(install / "Resource/Res2.gob");
    CHECK(sith::detectGames(install).empty());

    const stdfs::path cd = tmp / "cd";
    makeCd(cd, 1);
    touch(cd / "GAMEDATA/EXE/JK.EXE");
    touch(cd / "GAMEDATA/RESOURCE/RES2.GOB");
    touch(cd / "GAMEDATA/EPISODE/JK1.GOB");
    CHECK(sith::detectGames(cd).empty());
}

// Verify Game Files: the release's files, and every archive reads back.
void testVerify(const stdfs::path &tmp) {
    const stdfs::path install = tmp / "verify";
    const MetaEngine *engine = findEngine("sith");
    CHECK(engine);
    if (!engine)
        return;
    touch(install / "JK.EXE");
    const auto gob = makeGob({{"misc/a.txt", {'a'}}, {"misc/b.txt", {'b', 'c'}}});
    writeBytes(install / "Resource/Res2.gob", gob);
    writeBytes(install / "Episode/JK1.GOB", gob);
    CHECK(!engine->verifyGameFiles("jk", install));

    // A damaged archive is named, and so is a missing one of the release's.
    auto cut = gob;
    cut.resize(cut.size() - 1);
    writeBytes(install / "Resource/Res1hi.gob", cut);
    stdfs::remove(install / "Episode/JK1.GOB");
    const Error err = engine->verifyGameFiles("jk", install);
    CHECK(err);
    CHECK(err.message.find("Episode/JK1.GOB is missing") != std::string::npos);
    CHECK(err.message.find("Resource/Res1hi.gob: ") != std::string::npos);
    CHECK(err.message.find("Res2.gob") == std::string::npos);
}

// Mysteries of the Sith's the same, its archives .goo.
void testVerifyMots(const stdfs::path &tmp) {
    const stdfs::path install = tmp / "verify mots";
    const MetaEngine *engine = findEngine("sith");
    CHECK(engine);
    if (!engine)
        return;
    touch(install / "JKM.EXE");
    const auto goo = makeGob({{"misc/a.txt", {'a'}}});
    writeBytes(install / "Resource/JKMRES.GOO", goo);
    writeBytes(install / "Resource/JKMsndLO.goo", goo);
    writeBytes(install / "Episode/JKM.GOO", goo);
    CHECK(!engine->verifyGameFiles("mots", install));

    auto cut = goo;
    cut.resize(cut.size() - 1);
    writeBytes(install / "Resource/JKMsndLO.goo", cut);
    stdfs::remove(install / "Episode/JKM.GOO");
    const Error err = engine->verifyGameFiles("mots", install);
    CHECK(err);
    CHECK(err.message.find("Episode/JKM.GOO is missing") != std::string::npos);
    CHECK(err.message.find("Resource/JKMsndLO.goo: ") != std::string::npos);
    CHECK(err.message.find("JKMRES.GOO") == std::string::npos);
}

// The level select: -devMode after the command line given, once.
void testCommandLine() {
    using Settings = std::map<std::string, std::string>;
    CHECK(sith::gameCommandLine({}).empty());
    CHECK(sith::gameCommandLine(Settings{{"commandline", "-windowGUI"}}) == "-windowGUI");
    CHECK(sith::gameCommandLine(Settings{{"levelselect", "off"}}).empty());
    CHECK(sith::gameCommandLine(Settings{{"levelselect", "on"}}) == "-devMode");
    CHECK(sith::gameCommandLine(Settings{{"levelselect", "on"}, {"commandline", "-windowGUI"}}) ==
          "-windowGUI -devMode");
    CHECK(sith::gameCommandLine(Settings{{"levelselect", "on"}, {"commandline", "-DEVMODE"}}) == "-DEVMODE");
    CHECK(sith::gameCommandLine(Settings{{"levelselect", "on"}, {"commandline", "devMode"}}) == "devMode");
}

} // namespace

static const reluva::test::Suite
    kSuite("sith.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
               {"names' case", [](const std::filesystem::path &tmp) { testNamesCase(tmp); }},
               {"Mysteries of the Sith", [](const std::filesystem::path &tmp) { testMots(tmp); }},
               {"not the game", [](const std::filesystem::path &tmp) { testNotTheGame(tmp); }},
               {"command line", [](const std::filesystem::path &) { testCommandLine(); }},
               {"verify game files", [](const std::filesystem::path &tmp) { testVerify(tmp); }},
               {"verify Mysteries of the Sith", [](const std::filesystem::path &tmp) { testVerifyMots(tmp); }},
           });
