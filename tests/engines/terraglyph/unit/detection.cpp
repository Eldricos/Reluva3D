// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// TerraGlyph's unit tests: recognising Phantom of the Knight in a folder
// it runs from.
//
//   reluva-tests terraglyph.unit.detection

#include "engines/registry.h"

#include "tests/support/test.h"

#include <fstream>

using namespace reluva;

namespace {

void touch(const std::filesystem::path &file) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file) << "not the game's";
}

void testRegistered() {
    const MetaEngine *engine = findEngine("terraglyph");
    CHECK(engine != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("terraglyph");
    CHECK(engine && engine->detect(tmp).empty());
}

// A release not in the table is still found by its files' names, in any
// case, as an unknown release.
void testUnknownRelease(const std::filesystem::path &tmp) {
    touch(tmp / "SCOOBY.EXE");
    touch(tmp / "OBJECT.INI");
    const MetaEngine *engine = findEngine("terraglyph");
    CHECK(engine != nullptr);
    const std::vector<DetectedGame> found = engine->detect(tmp);
    CHECK(found.size() == 1);
    CHECK(found[0].gameId == "phantom");
    CHECK(found[0].description == "Scooby-Doo! Phantom of the Knight (unknown release)");
}

// Scooby.exe without object.ini may be Jinx at the Sphinx, so isn't taken
// for this game.
void testProgramAlone(const std::filesystem::path &tmp) {
    touch(tmp / "Scooby.exe");
    touch(tmp / "Mummy.mms");
    const MetaEngine *engine = findEngine("terraglyph");
    CHECK(engine && engine->detect(tmp).empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("terraglyph.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
               {"program alone", [](const std::filesystem::path &tmp) { testProgramAlone(tmp); }},
           });
