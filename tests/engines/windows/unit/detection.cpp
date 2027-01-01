// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows's unit tests: detection. Add a file (and its topic, in the
// engine's CMakeLists.txt) for each part of the engine as it grows.

#include "common/settings.h"
#include "emulation/x86/cpu_profile.h"
#include "engines/registry.h"
#include "engines/windows/host.h"
#include "engines/windows/records.h"

#include "tests/support/test.h"

#include <algorithm>
#include <fstream>
#include <set>

using namespace reluva;

namespace {

void testRegistered() {
    const MetaEngine *engine = findEngine("windows");
    CHECK(engine != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("windows");
    CHECK(engine && engine->detect(tmp).empty());
}

// Each record is a row of detection's table, under an id of its own, with
// a program among its files and a processor Reluva knows, if it names one;
// the host's setup and the launcher's hooks give what it says.
void testRecords() {
    const MetaEngine *engine = findEngine("windows");
    const auto table = windows::detectionTable();
    CHECK(table.size() == windows::gameRecords().size());
    std::set<std::string> ids;
    for (const windows::GameRecord &r : windows::gameRecords()) {
        CHECK(ids.insert(r.gameId).second);
        CHECK(!r.program.empty() && !r.files.empty());
        CHECK(std::any_of(r.files.begin(), r.files.end(), [&](const FileSignature &f) {
            std::string name = f.name;
            std::replace(name.begin(), name.end(), '/', '\\');
            return name == r.program;
        }));
        CHECK(r.cpu.empty() || x86::findCpuProfile(r.cpu));
        const windows::HostSetup setup = windows::setupFor(r, "game", "saves");
        CHECK(setup.cpu == r.cpu && setup.memoryMb == r.memoryMb && setup.natives == r.natives);
        if (!engine)
            continue;
        CHECK(engine->titleInfo(r.gameId, {}).name == r.name);
        CHECK(engine->iconCandidates(r.gameId) == r.icons);
        CHECK(engine->gameplayCapabilities(r.gameId).nativeControls == r.nativeControls);
        CHECK(engine->gameplayCapabilities(r.gameId).nativeControlsNotice == r.nativeControlsNotice);
    }
    CHECK(engine && engine->titleInfo("not a game", {}).name.empty());
}

// The demo's files by name, but not its bytes, aren't it: neither detected
// nor its record found.
void testWrongFiles(const std::filesystem::path &tmp) {
    const windows::GameRecord &r = windows::gameRecords().front();
    for (const FileSignature &f : r.files) {
        std::filesystem::create_directories((tmp / f.name).parent_path());
        std::ofstream(tmp / f.name) << "not the game";
    }
    const MetaEngine *engine = findEngine("windows");
    CHECK(engine && engine->detect(tmp).empty());
    CHECK(windows::findRecord(r.gameId, tmp) == nullptr);
    CHECK(engine && engine->verifyGameFiles(r.gameId, tmp));
}

} // namespace

// A record's Voodoo: none without the part; a Voodoo Graphics, or the
// board the player names, with the player's Glide options; its pipeline
// drawing the MiniGL only when asked; and those options offered with the
// game alone.
void testVoodoo() {
    CHECK(!windows::voodooBoard(windows::kXpCalls, {{settings::kGlideBoard, "voodoo2"}}));
    const auto plain = windows::voodooBoard(windows::kVoodooOpenGl, {});
    CHECK(plain && plain->generation == glide::voodoo1Board().generation && plain->tmus == 1);
    const auto chosen = windows::voodooBoard(windows::kVoodooOpenGl,
                                             {{settings::kGlideBoard, "voodoo2"}, {settings::kGlideVideoFilter, "on"}});
    CHECK(chosen && chosen->generation == glide::Generation::kVoodoo2 &&
          chosen->videoFilter == glide::VideoFilter::kOn);
    const auto unknown = windows::voodooBoard(windows::kVoodooOpenGl, {{settings::kGlideBoard, "voodoo9"}});
    CHECK(unknown && unknown->generation == glide::voodoo1Board().generation);
    CHECK(!windows::miniGlByPipeline({}));
    CHECK(!windows::miniGlByPipeline({{settings::kMiniGlDrawing, "direct3d"}}));
    CHECK(windows::miniGlByPipeline({{settings::kMiniGlDrawing, "glide"}}));
    const MetaEngine *engine = findEngine("windows");
    if (!engine)
        return;
    for (const windows::GameRecord &r : windows::gameRecords()) {
        const auto offered = engine->options(r.gameId, {});
        const bool board = std::any_of(offered.begin(), offered.end(),
                                       [](const GameOption &o) { return o.key == settings::kGlideBoard; });
        const bool drawing = std::any_of(offered.begin(), offered.end(),
                                         [](const GameOption &o) { return o.key == settings::kMiniGlDrawing; });
        CHECK(board == bool(r.parts & windows::kVoodooOpenGl));
        CHECK(drawing == board);
        CHECK(windows::setupFor(r, "game", "saves").natives >= (board ? x86::Cpu::kMostNatives : 0));
    }
}

static const reluva::test::Suite
    kSuite("windows.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"records", [](const std::filesystem::path &) { testRecords(); }},
               {"wrong files", [](const std::filesystem::path &tmp) { testWrongFiles(tmp); }},
               {"voodoo", [](const std::filesystem::path &) { testVoodoo(); }},
           });
