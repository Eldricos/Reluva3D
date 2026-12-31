// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Torque Game Builder's unit tests: importing The Haunting of Majesty Manor
// from its installer, its CD's image or an install, and Verify Game Files.

#include "common/stream.h"
#include "common/zip.h"
#include "engines/registry.h"
#include "engines/tgb/detection.h"
#include "engines/tgb/majestymanor/files.h"

#include "tests/support/iso_writer.h"
#include "tests/support/nsis_writer.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;
using test::NSISStep;

const std::vector<uint8_t> kText = {'n', 'o', 't', ' ', 't', 'h', 'e', ' ', 'g', 'a', 'm', 'e', '\'', 's'};
constexpr unsigned kProgramFolder = 21; // the installer's variable for it

/** An installer of the game's own files, a few of them, and some of what it brings beside them. */
std::vector<uint8_t> installer() {
    const std::string folder = test::nsisVariable(kProgramFolder);
    return test::makeNSIS({{NSISStep::kEnter, folder, {}},
                           {NSISStep::kFile, "GHOST Hunters.exe", kText},
                           {NSISStep::kFile, "OpenAL32.dll", kText},
                           {NSISStep::kFile, "main.cs", {1, 2, 3}},
                           {NSISStep::kEnter, folder + "\\ghost_hunter", {}},
                           {NSISStep::kFile, "main.cs.dso", {4, 5}},
                           {NSISStep::kEnter, folder + "\\common\\gui", {}},
                           {NSISStep::kFile, "a.png", {6}}});
}

const ImportPlan::File *fileOf(const ImportPlan &plan, const std::string &to) {
    const auto found =
        std::find_if(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
    return found == plan.files.end() ? nullptr : &*found;
}

/** Imports what's in `source`, which is all of the game installer() has, and finds it again. */
void checkImport(const stdfs::path &source, const stdfs::path &dest) {
    const MetaEngine *engine = findEngine("tgb");
    const std::vector<ImportPlan> plans = engine->planImport(source);
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    const ImportPlan &plan = plans[0];
    CHECK(plan.game.gameId == "majestymanor" && plan.incomplete.empty());
    CHECK(plan.files.size() == 4 && fileOf(plan, "common/gui/a.png") && !fileOf(plan, "OpenAL32.dll"));
    CHECK(!runImport(plan, dest, nullptr));
    std::vector<uint8_t> script;
    CHECK(readFile(dest / "ghost_hunter/main.cs.dso", script) && script == std::vector<uint8_t>({4, 5}));
    const std::vector<DetectedGame> found = engine->detect(dest);
    CHECK(found.size() == 1 && found[0].description.find("unknown release") != std::string::npos);
}

void testFromInstaller(const stdfs::path &tmp) {
    stdfs::create_directories(tmp / "cd");
    test::writeFile(tmp / "cd/SETUP.EXE", installer());
    checkImport(tmp / "cd", tmp / "game");
    checkImport(tmp / "cd/SETUP.EXE", tmp / "again");
}

void testFromImage(const stdfs::path &tmp) {
    stdfs::create_directories(tmp / "cd");
    test::writeFile(tmp / "cd/disc.iso", test::makeIsoImage({{"SETUP.EXE", installer()}}, "GHUNT"));
    checkImport(tmp / "cd", tmp / "game");
}

// An install, with what its uninstaller and the game left there; then the
// CD beside it, for a file it has lost.
void testFromInstall(const stdfs::path &tmp) {
    for (const char *folder : {"game/common/gui", "game/ghost_hunter/data/savefiles"})
        stdfs::create_directories(tmp / folder);
    test::writeFile(tmp / "game/GHOST Hunters.exe", kText);
    test::writeFile(tmp / "game/main.cs", {1, 2, 3});
    test::writeFile(tmp / "game/console.log", kText);
    test::writeFile(tmp / "game/Uninstall Ghost Hunters Majesty Manor.exe", kText);
    test::writeFile(tmp / "game/ghost_hunter/main.cs.dso", {4, 5});
    test::writeFile(tmp / "game/ghost_hunter/data/savefiles/playernames.xav", kText);
    const MetaEngine *engine = findEngine("tgb");
    std::vector<ImportPlan> plans = engine->planImport(tmp / "game");
    CHECK(plans.size() == 1 && plans[0].files.size() == 4 &&
          fileOf(plans[0], "ghost_hunter/data/savefiles/playernames.xav"));
    test::writeFile(tmp / "game/setup.exe", installer());
    plans = engine->planImport(tmp / "game");
    CHECK(plans.size() == 1 && plans[0].files.size() == 5 && fileOf(plans[0], "common/gui/a.png"));
    CHECK(plans.size() == 1 && !fileOf(plans[0], "main.cs")->installer);
}

// Other games' installers, and folders without one.
void testNoGame(const stdfs::path &tmp) {
    const MetaEngine *engine = findEngine("tgb");
    CHECK(engine->planImport(tmp).empty());
    test::writeFile(tmp / "setup.exe", kText);
    test::writeFile(tmp / "disc.iso", kText);
    CHECK(engine->planImport(tmp).empty());
    test::writeFile(tmp / "setup.exe", test::makeNSIS({{NSISStep::kEnter, test::nsisVariable(kProgramFolder), {}},
                                                       {NSISStep::kFile, "main.cs", kText}}));
    CHECK(engine->planImport(tmp).empty());
}

// What the release has is known: a file that comes out different stops the
// import, and one that isn't there is counted.
void testExpected(const stdfs::path &tmp) {
    test::writeFile(tmp / "setup.exe", installer());
    std::vector<ImportPlan> plans = tgb::planImport("tgb", tmp);
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    ImportPlan &plan = plans[0];
    const std::array<uint8_t, 2> script = {4, 5};
    std::vector<tgb::KnownFile> release = {{"Ghost_Hunter/main.cs.dso", 2, crc32(script.data(), script.size())},
                                           {"common/gui/b.png", 1, 0}};
    CHECK(tgb::expectFiles(plan, release) == 1);
    CHECK(fileOf(plan, "ghost_hunter/main.cs.dso")->crc && !fileOf(plan, "main.cs")->crc);
    CHECK(!runImport(plan, tmp / "whole", nullptr));
    release[0].crc ^= 1;
    CHECK(tgb::expectFiles(plan, release) == 1);
    const Error err = runImport(plan, tmp / "damaged", nullptr);
    CHECK(err && err.message.find("ghost_hunter/main.cs.dso is damaged in setup.exe") != std::string::npos);
    CHECK(!stdfs::exists(tmp / "damaged/GHOST Hunters.exe"));
}

void testVerify(const stdfs::path &tmp) {
    stdfs::create_directories(tmp / "ghost_hunter");
    test::writeFile(tmp / "ghost_hunter/main.cs.dso", {4, 5});
    test::writeFile(tmp / "ghost_hunter/a.xpng", {6, 7});
    test::writeFile(tmp / "ghost_hunter/b.xpng", {8});
    const auto crc = [](std::vector<uint8_t> bytes) { return crc32(bytes.data(), bytes.size()); };
    std::vector<tgb::KnownFile> release = {{"ghost_hunter/main.cs.dso", 2, crc({4, 5})},
                                           {"ghost_hunter/a.xpng", 2, crc({6, 7})},
                                           {"ghost_hunter/b.xpng", 1, crc({8})}};
    CHECK(!verifyFiles(tmp, tgb::releaseFileChecks(release)));
    test::writeFile(tmp / "ghost_hunter/a.xpng", {6, 6});
    test::writeFile(tmp / "ghost_hunter/b.xpng", {8, 8});
    stdfs::remove(tmp / "ghost_hunter/main.cs.dso");
    const Error err = verifyFiles(tmp, tgb::releaseFileChecks(release));
    CHECK(err && err.message.find("main.cs.dso is missing") != std::string::npos);
    CHECK(err && err.message.find("a.xpng: its contents aren't the game's") != std::string::npos);
    CHECK(err && err.message.find("b.xpng: 2 bytes, not 1") != std::string::npos);

    // An unknown release, as a made-up install is: only that what it starts from is there.
    const stdfs::path install = tmp / "install";
    stdfs::create_directories(install / "ghost_hunter");
    for (const char *file : {"GHOST Hunters.exe", "main.cs", "ghost_hunter/main.cs.dso"})
        test::writeFile(install / file, kText);
    test::checkVerifyGameFiles("tgb", "majestymanor", install, "main.cs");
}

// The list of the CD's files has each once, and those it's recognised by as detection has them.
void testReleaseFiles() {
    std::set<std::string> paths;
    for (const tgb::KnownFile &file : tgb::majestymanor::files())
        CHECK(paths.insert(file.path).second && tgb::takenByImport(file.path) && file.size > 0);
    for (const GameVariant &variant : tgb::variants())
        for (const FileSignature &sig : variant.files) {
            const auto files = tgb::majestymanor::files();
            CHECK(std::any_of(files.begin(), files.end(), [&](const tgb::KnownFile &file) {
                return sig.name == file.path && sig.size == int64_t(file.size);
            }));
        }
}

} // namespace

static const reluva::test::Suite kSuite("tgb.unit.import",
                                        {
                                            {"from the installer", testFromInstaller},
                                            {"from an image", testFromImage},
                                            {"from an install", testFromInstall},
                                            {"no game", testNoGame},
                                            {"expected files", testExpected},
                                            {"verify", testVerify},
                                            {"release's files", [](const stdfs::path &) { testReleaseFiles(); }},
                                        });
