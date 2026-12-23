// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Birth of the Federation's unit tests: detection.

#include "common/detection.h"
#include "engines/registry.h"

#include "tests/support/test.h"

#include <algorithm>
#include <fstream>

using namespace reluva;

namespace {

void testRegistered() {
    const MetaEngine *engine = findEngine("botf");
    CHECK(engine != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("botf");
    CHECK(engine && engine->detect(tmp).empty());
}

// A release not in the table is found by its files' names alone, as an
// unknown release.
void testUnknownRelease(const std::filesystem::path &tmp) {
    for (const char *name : {"stbof.res", "sfx.snd"})
        std::ofstream(tmp / name) << "x";
    const MetaEngine *engine = findEngine("botf");
    const auto found = engine ? engine->detect(tmp) : std::vector<DetectedGame>{};
    CHECK(found.size() == 1);
    CHECK(!found.empty() && found[0].gameId == "botf" &&
          found[0].description == "Star Trek: Birth of the Federation (unknown release)");
}

void touch(const std::filesystem::path &file) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file) << "x";
}

bool planned(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
}

// A minimum install, then its CD: the CD gives only what the install
// leaves on it, into the folders the game looks in.
void testImport(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("botf");
    if (!engine)
        return reluva::test::fail("botf isn't registered");
    const auto install = tmp / "install";
    for (const char *name : {"stbof.res", "sfx.snd", "trek.exe", "ENGLISH/INTRO.WAV"})
        touch(install / name);
    std::ofstream(install / "Stbof.ini") << "CDPATH=D:\\\r\nLANGUAGE=ENGLISH\r\nINSTALL=MINIMUM\r\n";
    const auto cd = tmp / "cd";
    for (const char *name : {"MUSIC.SND", "SFX.SND", "SETUP.EXE", "ENGLISH/OPEN.AVI", "ENGLISH/FEDALLIEOG.WAV",
                             "ENGLISH/INTRO.WAV", "ENGLISH/STBOF.RES", "GERMAN/OPEN.AVI"})
        touch(cd / name);

    auto plans = engine->planImport(install);
    CHECK(plans.size() == 1 && plans[0].incomplete.empty() && plans[0].addFolderLabel == "Add CD or Installed Game...");
    if (plans.size() != 1)
        return;
    ImportPlan plan = plans[0];
    CHECK(plan.files.size() == 5 && !plan.notes.empty() && plan.notes[0].find("music and movies") != std::string::npos);
    std::string message;
    CHECK(engine->addToImport(plan, cd, message));
    CHECK(plan.files.size() == 8 && planned(plan, "MUSIC.SND") && planned(plan, "ENGLISH/OPEN.AVI") &&
          planned(plan, "ENGLISH/FEDALLIEOG.WAV") && !planned(plan, "SETUP.EXE") && !planned(plan, "SFX.SND") &&
          !planned(plan, "GERMAN/OPEN.AVI"));
    CHECK(plan.notes.size() == 1 && plan.notes[0].find("everything the game has") != std::string::npos);
    CHECK(!engine->addToImport(plan, cd, message) && message == "its files are being copied already");
    CHECK(!engine->addToImport(plan, tmp / "nothing", message));

    // The CD alone can't be played: the game is installed by its own setup.
    plans = engine->planImport(cd);
    CHECK(plans.size() == 1 && !plans.empty() && !plans[0].incomplete.empty() && planned(plans[0], "MUSIC.SND"));

    // Both in one folder: one plan with everything; once copied, nothing
    // is missing.
    plans = engine->planImport(tmp);
    CHECK(plans.size() == 1 && !plans.empty() && plans[0].files.size() == 8 && plans[0].incomplete.empty());
    if (plans.size() != 1)
        return;
    const auto dest = tmp / "copied";
    CHECK(!runImport(plans[0], dest, {}));
    CHECK(!engine->detect(dest).empty() && engine->missingContent("botf", dest).empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("botf.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
               {"import", [](const std::filesystem::path &tmp) { testImport(tmp); }},
           });
