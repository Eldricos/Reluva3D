// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Alpha Team's import: the install as it is, with the files the
// installer leaves on the CD (the intro movie, the readme and licence)
// beside the program. Every file is made up in the test.

#include "engines/registry.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <string>

using namespace reluva;

namespace {

void writeInstall(const std::filesystem::path &dir) {
    for (const char *name : {"LEGOATeam.exe", "Bhvr.pac", "Locale_en.pac", "NiMain.dll"})
        test::writeFile(dir / name, {'x'});
}

void writeCd(const std::filesystem::path &dir) {
    for (const char *name : {"lmiintro.avi", "readme.txt", "license.txt", "data1.hdr", "data1.cab", "setup.exe"})
        test::writeFile(dir / name, {'y'});
}

bool plans(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
}

// The install, then the CD added to it; the CD's installer isn't copied.
void testInstallThenCd(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("netimmerse");
    if (!engine)
        return test::fail("netimmerse isn't registered");
    writeInstall(tmp / "install");
    writeCd(tmp / "cd");
    std::vector<ImportPlan> found = engine->planImport(tmp / "install");
    CHECK(found.size() == 1);
    if (found.empty())
        return;
    ImportPlan &plan = found[0];
    CHECK(plan.game.gameId == "legoalphateam" && plan.files.size() == 4 && plan.incomplete.empty());
    CHECK(plan.notes.size() == 1 && plan.notes[0].find("intro movie") != std::string::npos);
    std::string message;
    CHECK(engine->addToImport(plan, tmp / "cd", message));
    CHECK(plans(plan, "lmiintro.avi") && plans(plan, "readme.txt") && plans(plan, "license.txt"));
    CHECK(!plans(plan, "data1.cab") && !plans(plan, "setup.exe") && plan.files.size() == 7);
    CHECK(plan.notes.size() == 1 && plan.notes[0].find("everything") != std::string::npos);
    CHECK(!engine->addToImport(plan, tmp / "cd", message) && message.find("already") != std::string::npos);
    CHECK(!engine->addToImport(plan, tmp / "other", message));

    // Imported, it's the game, with its readme offered.
    CHECK(!runImport(plan, tmp / "game", nullptr));
    CHECK(engine->detect(tmp / "game").size() == 1);
    CHECK(engine->documents("legoalphateam").size() == 2);
}

// Both side by side, picked at once; the CD alone waits for the install.
void testTogetherAndCdAlone(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("netimmerse");
    if (!engine)
        return test::fail("netimmerse isn't registered");
    writeInstall(tmp / "both" / "LEGO Alpha Team");
    writeCd(tmp / "both" / "LEGOATEN");
    std::vector<ImportPlan> both = engine->planImport(tmp / "both");
    CHECK(both.size() == 1 && both[0].files.size() == 7 && both[0].incomplete.empty());
    writeCd(tmp / "cd");
    std::vector<ImportPlan> alone = engine->planImport(tmp / "cd");
    CHECK(alone.size() == 1 && !alone[0].incomplete.empty());
    CHECK(engine->planImport(tmp / "missing").empty());
}

} // namespace

static const reluva::test::Suite kSuite("netimmerse.unit.import",
                                        {
                                            {"install, then the CD", testInstallThenCd},
                                            {"together, and the CD alone", testTogetherAndCdAlone},
                                        });
