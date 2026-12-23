// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo's unit tests: recognising Jinx at the Sphinx in a folder it
// runs from.
//
//   reluva-tests scoobydoo.unit.detection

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
    const MetaEngine *engine = findEngine("scoobydoo");
    CHECK(engine != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("scoobydoo");
    CHECK(engine && engine->detect(tmp).empty());
}

// A release not in the table is still found by its files' names, in any
// case, as an unknown release.
void testUnknownRelease(const std::filesystem::path &tmp) {
    touch(tmp / "SCOOBY.EXE");
    touch(tmp / "mummy.MMS");
    const MetaEngine *engine = findEngine("scoobydoo");
    CHECK(engine != nullptr);
    const std::vector<DetectedGame> found = engine->detect(tmp);
    CHECK(found.size() == 1);
    CHECK(found[0].gameId == "jinx");
    CHECK(found[0].description == "Scooby-Doo! Jinx at the Sphinx (unknown release)");
}

// Scooby.exe without Mummy.mms may be another of the series' games, so
// isn't taken for this one.
void testProgramAlone(const std::filesystem::path &tmp) {
    touch(tmp / "Scooby.exe");
    const MetaEngine *engine = findEngine("scoobydoo");
    CHECK(engine && engine->detect(tmp).empty());
}

// The CD's root, its program in the Jinx folder, isn't a folder to run
// from: it's imported.
void testCdRoot(const std::filesystem::path &tmp) {
    touch(tmp / "Jinx" / "Scooby.exe");
    touch(tmp / "Jinx" / "Mummy.mms");
    const MetaEngine *engine = findEngine("scoobydoo");
    CHECK(engine && engine->detect(tmp).empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("scoobydoo.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
               {"program alone", [](const std::filesystem::path &tmp) { testProgramAlone(tmp); }},
               {"CD root", [](const std::filesystem::path &tmp) { testCdRoot(tmp); }},
           });
