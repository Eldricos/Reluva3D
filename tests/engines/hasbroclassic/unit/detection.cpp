// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hasbro Classic Games' unit tests: recognising a game, what it lacks of
// its CD, and Verify Game Files.

#include "engines/registry.h"

#include "tests/engines/hasbroclassic/classiccard_fixture.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;

const MetaEngine &engine() {
    return *findEngine("hasbroclassic");
}

void testRegistered() {
    CHECK(findEngine("hasbroclassic") != nullptr);
}

// A folder with none of a release's files isn't recognised, nor is the CD, which isn't to be run from.
void testOtherFolders(const stdfs::path &tmp) {
    CHECK(engine().detect(tmp).empty());
    test::writeClassicCardCd(tmp / "cd");
    CHECK(engine().detect(tmp / "cd").empty());
}

void testUnknownRelease(const stdfs::path &tmp) {
    test::writeClassicCardInstall(tmp);
    const auto found = engine().detect(tmp);
    CHECK(found.size() == 1 && found[0].gameId == "classiccard" &&
          found[0].description == "Parker Brothers Classic Card Games (unknown release)");
    const GameTitleInfo title = engine().titleInfo("classiccard", tmp);
    CHECK(title.name == "Parker Brothers Classic Card Games" && title.language.empty());
}

void testMissingContent(const stdfs::path &tmp) {
    test::writeClassicCardInstall(tmp);
    const auto missing = [&] { return engine().missingContent("classiccard", tmp); };
    CHECK(engine().missingParts("classiccard", tmp, {}).empty());
    CHECK(missing().find("movies and music") != std::string::npos);
    for (const char *name : {"BoogieMan", "Descarga", "RicosRhumba", "SharkysBlues", "SwinginTime", "YouGotRhythm"})
        test::writeFile(tmp / "cd" / "Wav" / (std::string(name) + ".wav"), {1});
    CHECK(missing().find("CD's movies. ") != std::string::npos);
    for (const char *name :
         {"Cards_Intro_final", "ClassicIntro", "CribbageFinished", "FreeParkingFinal", "Gin_Final", "Hearts_Final",
          "MilleBorneFinal", "Mix_AceTALK01", "RackoFinished", "Rook_Final", "Solitaire_Final", "Spades_Final"})
        test::writeFile(tmp / "cd" / "Ace Smacks" / (std::string(name) + ".smk"), {1});
    CHECK(missing().empty());
}

// The CD's movies aren't asked for, but one cut short is told of.
void testVerify(const stdfs::path &tmp) {
    const auto verify = [&] { return engine().verifyGameFiles("classiccard", tmp).message; };
    test::writeClassicCardInstall(tmp, true);
    CHECK(verify().empty());
    test::writeFile(tmp / "cd" / "Ace Smacks" / "ClassicIntro.smk", {1});
    CHECK(verify().find("cd/Ace Smacks/ClassicIntro.smk: ") != std::string::npos);
    // Another release has other files, but these it must have.
    stdfs::remove_all(tmp);
    test::writeClassicCardInstall(tmp);
    stdfs::remove(tmp / "Anim" / "char100.obj");
    CHECK(verify().empty());
    stdfs::remove(tmp / "Sounds" / "classic.ds");
    CHECK(verify().find("Sounds/classic.ds is missing") != std::string::npos);
}

} // namespace

static const reluva::test::Suite kSuite("hasbroclassic.unit.detection",
                                        {
                                            {"registered", [](const std::filesystem::path &) { testRegistered(); }},
                                            {"other folders", testOtherFolders},
                                            {"an unknown release", testUnknownRelease},
                                            {"missing content", testMissingContent},
                                            {"verify game files", testVerify},
                                        });
