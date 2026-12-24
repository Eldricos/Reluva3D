// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine's unit tests: importing Streets of SimCity from its
// CD, from an install, or from both, into one folder it runs from.

#include "engines/registry.h"
#include "engines/sparkal/detection.h"

#include "tests/support/test.h"

#include <algorithm>
#include <fstream>

using namespace reluva;
using namespace reluva::sparkal;

namespace {

void touch(const std::filesystem::path &file, const std::string &bytes = "not the game's") {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file) << bytes;
}

// The CD as it is laid out: the program in exe, the data folders beside
// it in the CD's case, and what the game doesn't need.
void writeCd(const std::filesystem::path &dir) {
    touch(dir / "SETUP.EXE");
    touch(dir / "autorun.inf");
    touch(dir / "DX5" / "Directx" / "DXSETUP.EXE");
    touch(dir / "setup" / "_SETUP.DLL");
    touch(dir / "exe" / "Streets.exe");
    touch(dir / "exe" / "SMACKW32.DLL");
    touch(dir / "GEO" / "SIM3D1.MAX");
    touch(dir / "GEO" / "SIM3D2.MAX");
    touch(dir / "GEO" / "SIM3D3.MAX");
    touch(dir / "SMK" / "intro.smk");
    touch(dir / "Cities" / "Tutorial.sc2");
    touch(dir / "Games" / "Careers" / "Granny.str", "the CD's");
    touch(dir / "SOUND" / "RADIO" / "STATIONS" / "JAZZ" / "MUSIC" / "jazz1.wav");
    touch(dir / "X" / "ups" / "wave.smk");
}

// An install as the installer leaves it: lower case folders, and its log.
void writeInstall(const std::filesystem::path &dir) {
    touch(dir / "Streets.exe");
    touch(dir / "SMACKW32.DLL");
    touch(dir / "DeIsL1.isu");
    touch(dir / "cities" / "Tutorial.sc2");
    touch(dir / "games" / "careers" / "Granny.str", "the player's");
}

const ImportPlan::File *planned(const ImportPlan &plan, const std::string &to) {
    const auto it =
        std::find_if(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
    return it == plan.files.end() ? nullptr : &*it;
}

bool notes(const ImportPlan &plan, const std::string &words) {
    return std::any_of(plan.notes.begin(), plan.notes.end(),
                       [&](const std::string &n) { return n.find(words) != std::string::npos; });
}

// The CD alone is all the game needs: its program at the top, its data
// folders as the program spells them, and none of the rest.
void testFromCd(const std::filesystem::path &tmp) {
    writeCd(tmp / "cd");
    const MetaEngine *engine = findEngine("sparkal");
    CHECK(engine != nullptr);
    std::vector<ImportPlan> found = engine->planImport(tmp / "cd");
    CHECK(found.size() == 1);
    if (found.empty())
        return;
    const ImportPlan &plan = found[0];
    CHECK(plan.game.gameId == kStreetsId);
    CHECK(planned(plan, "Streets.exe") && planned(plan, "SMACKW32.DLL"));
    CHECK(planned(plan, "geo/SIM3D1.MAX") && planned(plan, "smk/intro.smk"));
    CHECK(planned(plan, "cities/Tutorial.sc2") && planned(plan, "x/ups/wave.smk"));
    CHECK(planned(plan, "sound/RADIO/STATIONS/JAZZ/MUSIC/jazz1.wav"));
    CHECK(!planned(plan, "SETUP.EXE") && !planned(plan, "autorun.inf") && !planned(plan, "setup/_SETUP.DLL"));
    CHECK(std::none_of(plan.files.begin(), plan.files.end(),
                       [](const ImportPlan::File &f) { return f.to.find("DXSETUP") != std::string::npos; }));
    // Its files aren't the release's own, so it's an unknown one.
    CHECK(plan.game.description.find("unknown release") != std::string::npos);
    CHECK(plan.notes.size() == 1 && notes(plan, "Not a release Reluva knows") && plan.incomplete.empty());
    CHECK(plan.addPatchLabel.empty() && !plan.addFolderLabel.empty());

    // Imported, it's the game, and an install with the CD's data beside it.
    CHECK(!runImport(plan, tmp / "game", [](uint64_t, uint64_t) { return true; }));
    const std::vector<DetectedGame> games = engine->detect(tmp / "game");
    CHECK(games.size() == 1 && games[0].gameId == kStreetsId);
    const std::vector<GamePart> parts = findGameParts(tmp / "game");
    CHECK(parts.size() == 1 && parts[0].kind == GamePart::kInstall);
}

// An install without the CD: not imported yet, the CD being wanted (Discs
// Needed); the CD added after, its files only where the install has none,
// so the player's own careers are kept.
void testInstallThenCd(const std::filesystem::path &tmp) {
    writeInstall(tmp / "install");
    writeCd(tmp / "cd");
    const MetaEngine *engine = findEngine("sparkal");
    std::vector<ImportPlan> found = engine->planImport(tmp / "install");
    CHECK(found.size() == 1);
    if (found.empty())
        return;
    ImportPlan plan = found[0];
    CHECK(planned(plan, "Streets.exe") && planned(plan, "games/careers/Granny.str"));
    CHECK(!planned(plan, "DeIsL1.isu"));
    CHECK(plan.notes.size() == 1 && notes(plan, "The CD's data isn't here"));
    CHECK(plan.incomplete.find("CD") != std::string::npos);
    std::string message;
    CHECK(engine->addToImport(plan, tmp / "cd", message));
    CHECK(planned(plan, "geo/SIM3D2.MAX") && !planned(plan, "games/Careers/Granny.str"));
    const ImportPlan::File *career = planned(plan, "games/careers/Granny.str");
    CHECK(career && career->from == tmp / "install" / "games" / "careers" / "Granny.str");
    CHECK(std::count_if(plan.files.begin(), plan.files.end(),
                        [](const ImportPlan::File &f) { return f.to == "Streets.exe"; }) == 1);
    CHECK(plan.notes.size() == 1 && notes(plan, "Not a release Reluva knows") && plan.incomplete.empty());
    // Again, or something else: refused, saying why.
    CHECK(!engine->addToImport(plan, tmp / "cd", message) && !message.empty());
    touch(tmp / "other" / "x.txt");
    CHECK(!engine->addToImport(plan, tmp / "other", message) &&
          message.find("Streets of SimCity") != std::string::npos);
}

// An install and a copy of the CD side by side in one folder, the CD
// sorted first but the install's files kept; the CD missing a movie.
void testPartsAndGaps(const std::filesystem::path &tmp) {
    writeCd(tmp / "both" / "cd");
    writeInstall(tmp / "both" / "install");
    std::filesystem::remove(tmp / "both" / "cd" / "SMK" / "intro.smk");
    const MetaEngine *engine = findEngine("sparkal");
    const std::vector<GamePart> parts = findGameParts(tmp / "both");
    CHECK(parts.size() == 2 && parts[0].kind == GamePart::kInstall);
    std::vector<ImportPlan> found = engine->planImport(tmp / "both");
    CHECK(found.size() == 1);
    if (found.empty())
        return;
    const ImportPlan::File *career = planned(found[0], "games/careers/Granny.str");
    CHECK(career && career->from == tmp / "both" / "install" / "games" / "careers" / "Granny.str");
    CHECK(found[0].notes.size() == 1 && notes(found[0], "not found: smk/intro.smk") && !found[0].incomplete.empty());
}

// A folder with neither part isn't offered.
void testNothing(const std::filesystem::path &tmp) {
    touch(tmp / "GEO" / "SIM3D1.MAX");
    const MetaEngine *engine = findEngine("sparkal");
    CHECK(engine && engine->planImport(tmp).empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("sparkal.unit.import",
           {
               {"from the CD", [](const std::filesystem::path &tmp) { testFromCd(tmp); }},
               {"install, then the CD", [](const std::filesystem::path &tmp) { testInstallThenCd(tmp); }},
               {"parts and gaps", [](const std::filesystem::path &tmp) { testPartsAndGaps(tmp); }},
               {"nothing", [](const std::filesystem::path &tmp) { testNothing(tmp); }},
           });
