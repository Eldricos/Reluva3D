// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimAnt's content (T50): what a mod may patch and write, where its files
// go, the release's files and the player's own, and a start without a
// profile.
//
//   reluva-tests simant.unit.content

#include "engines/simant/content.h"
#include "tests/support/content_fixture.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::simant;
using namespace reluva::test;

namespace {

namespace stdfs = std::filesystem;

void testRules(const stdfs::path &tmp) {
    CHECK(isProgram("simantw.exe") && !isProgram("simantw.sym") && !isProgram("commdlg.dll"));
    const ContentScriptLimits limits = scriptLimits();
    CHECK(limits.writable("shared.dat") && limits.writable("sound/sad1.mid"));
    CHECK(!limits.writable("simantw.exe") && !limits.writable("simantw.exe.rpatch") && !limits.writable("a.lua"));
    CHECK(limits.readBytes >= 379458);

    // Its music folder as the release spells it, or else as the game names it.
    stdfs::create_directories(tmp / "game" / "Sound");
    CHECK(contentLayout(tmp / "game").folders == std::vector<std::string>({"Sound"}));
    CHECK(contentLayout(tmp / "none").folders == std::vector<std::string>({"SOUND"}));
    const ContentLayout layout = contentLayout(tmp / "game");
    CHECK(layout.game == "SimAnt" && std::ranges::count(layout.files, "*.dat") == 1 && layout.slots.empty());

    // All of the install but SIMANTW.SYM, and the 29 tunes.
    const std::vector<FileSignature> files = officialFiles("simant");
    CHECK(files.size() == 46 && officialFiles("other").empty());
    const auto has = [&](const std::string &name) {
        return std::ranges::any_of(files, [&](const FileSignature &f) { return f.name == name; });
    };
    CHECK(has("simantw.exe") && has("shared.dat") && has("sound/gamethme.mid") && !has("simantw.sym"));
    CHECK(secretFiles("simant") == std::vector<std::string>({"SIMANT.CFG"}) && secretFiles("other").empty());

    // Without a profile: no mods' folders and no patches.
    GameTarget target;
    target.path = tmp / "game";
    target.savePath = tmp / "saves";
    ContentFolderStart start;
    start.patches.emplace_back();
    CHECK(succeeded(startContent(target, start)) && start.layers.empty() && start.patches.empty());
}

} // namespace

static const reluva::test::Suite kSuite("simant.unit.content", {{"rules", testRules}});
