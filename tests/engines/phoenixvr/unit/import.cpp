// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: importing The Mystery of the Mummy from its CD's
// files or from an install, and the CD's leftovers it leaves behind.

#include "engines/phoenixvr/detection.h"
#include "engines/registry.h"

#include "tests/support/test.h"

#include <algorithm>
#include <fstream>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

void touch(const std::filesystem::path &file) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file) << "not the game's";
}

// A game folder as the CD holds it, leftovers and all.
void writeGameFolder(const std::filesystem::path &dir) {
    touch(dir / "game.exe");
    touch(dir / "Script.lst");
    touch(dir / "level1" / "warpAB.vr");
    touch(dir / "data" / "slot0.sav");
    touch(dir / "data" / "LoadBack.tga");
    touch(dir / "level4" / "mirror.dsp");
}

bool hasFile(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
}

void testFromCd(const std::filesystem::path &tmp) {
    touch(tmp / "SHSetup.exe");
    writeGameFolder(tmp / "The Mystery of the Mummy");
    const std::vector<ImportPlan> plans = findEngine("phoenixvr")->planImport(tmp);
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    const ImportPlan &plan = plans[0];
    CHECK(plan.game.gameId == "shmummy");
    CHECK(plan.files.size() == 3);
    CHECK(hasFile(plan, "game.exe") && hasFile(plan, "Script.lst") && hasFile(plan, "level1/warpAB.vr"));
    CHECK(!hasFile(plan, "SHSetup.exe"));
}

void testFromInstall(const std::filesystem::path &tmp) {
    writeGameFolder(tmp);
    const std::vector<ImportPlan> plans = findEngine("phoenixvr")->planImport(tmp);
    CHECK(plans.size() == 1 && plans[0].files.size() == 3);
}

void testNoGame(const std::filesystem::path &tmp) {
    touch(tmp / "game.exe");
    CHECK(findEngine("phoenixvr")->planImport(tmp).empty());
}

void testLeftovers() {
    CHECK(skippedByImport("data/slot3.tga"));
    CHECK(skippedByImport("DATA/Slot0.SAV"));
    CHECK(skippedByImport("level3/script.lst.bak"));
    CHECK(skippedByImport("level4/text_montkalf_note5.psd"));
    CHECK(!skippedByImport("level3/script.lst"));
    CHECK(!skippedByImport("data/EN/msgs.txt"));
}

} // namespace

static const reluva::test::Suite
    kSuite("phoenixvr.unit.import",
           {
               {"from the CD", [](const std::filesystem::path &tmp) { testFromCd(tmp); }},
               {"from an install", [](const std::filesystem::path &tmp) { testFromInstall(tmp); }},
               {"no game", [](const std::filesystem::path &tmp) { testNoGame(tmp); }},
               {"leftovers", [](const std::filesystem::path &) { testLeftovers(); }},
           });
