// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/registry.h"

#include "tests/support/test.h"

#include <filesystem>
#include <fstream>

using namespace reluva;

namespace {

void testRegistered() {
    const MetaEngine *engine = findEngine("yahtzee");
    CHECK(engine != nullptr);
}

void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("yahtzee");
    CHECK(engine && engine->detect(tmp).empty());
}

// Detection knows each edition only by its files' hashes, which made-up
// files can't have, so a whole install can't be made here: the game-files
// test has the real one. A made-up one fails, naming the program that isn't
// the edition's and the file that's gone.
void testVerify(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("yahtzee");
    if (!engine)
        return test::fail("yahtzee isn't registered");
    CHECK(engine->verifyGameFiles("yahtzee", tmp / "empty"));
    for (const char *name : {"YAHTZEE.EXE", "DLLS/WIN95/MSVCRT40.DLL", "DLLS/WIN95/MFC40.DLL", "DLLS/RWWIN/RWX20.DLL",
                             "DLLS/RWWIN/RWDX8D20.DLL", "SMACKW32.DLL", "ENGLISH/Econes1.rle"}) {
        std::filesystem::create_directories((tmp / "game" / name).parent_path());
        std::ofstream(tmp / "game" / name, std::ios::binary) << "made up";
    }
    const Error err = engine->verifyGameFiles("yahtzee", tmp / "game");
    CHECK(err);
    CHECK(err.message.find("MSS32.DLL is missing") != std::string::npos);
    CHECK(err.message.find("YAHTZEE.EXE: ") != std::string::npos);
    CHECK(err.message.find("SMACKW32.DLL") == std::string::npos);
}

// Every mode but Classic, and the movies, need the CD's files beside the
// game, as an import from the CD puts them (YAHTZEE.ID at the top).
void testMissingContent(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("yahtzee");
    if (!engine)
        return test::fail("yahtzee isn't registered");
    std::filesystem::create_directories(tmp / "game" / "YAHTZEE");
    std::ofstream(tmp / "game" / "YAHTZEE" / "YAHTZEE.EXE", std::ios::binary) << "made up";
    CHECK(engine->missingContent("yahtzee", tmp / "game").find("only Classic") != std::string::npos);
    std::ofstream(tmp / "game" / "YAHTZEE.ID", std::ios::binary) << "made up";
    CHECK(engine->missingContent("yahtzee", tmp / "game").empty());
}

void testLauncherDetails() {
    const MetaEngine *engine = findEngine("yahtzee");
    if (!engine)
        return test::fail("yahtzee isn't registered");
    CHECK(engine->titleInfo("yahtzee", {}).name == "Ultimate Yahtzee");
    const auto documents = engine->documents("yahtzee");
    CHECK(documents.size() == 12);
    for (const auto &document : documents)
        CHECK(document.file.find("README") != std::string::npos ? document.reader.empty() : !document.reader.empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("yahtzee.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"verify game files", testVerify},
               {"launcher details", [](const std::filesystem::path &) { testLauncherDetails(); }},
               {"missing content", testMissingContent},
           });
