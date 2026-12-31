// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The farms Continue Game offers.

#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/simfarm/saves.h"
#include "tests/support/zip_writer.h"
#include "tests/support/test.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <vector>

namespace {

using namespace reluva;

void testSaves(const std::filesystem::path &tmp) {
    CHECK(simfarm::savedFarms(tmp / "none").empty());
    const std::vector<uint8_t> farm(139072);
    for (const char *name : {"ZOE.SFM", "Acres.sfm", "MINE.CRP", "TOOLONGNAME.SFM", "MY FARM.SFM", ".SFM", "A.B.SFM"})
        test::writeFile(tmp / name, farm);
    test::writeFile(tmp / "SHORT.SFM", {1, 2, 3});
    std::filesystem::create_directories(tmp / "FOLDER.SFM");

    const MetaEngine *engine = findEngine("simfarm");
    GameTarget target;
    target.gameId = "simfarm";
    target.path = tmp;
    target.savePath = tmp;
    const std::vector<SavedGameInfo> farms = engine->savedGames(target);
    CHECK(farms.size() == 2);
    if (farms.size() == 2) {
        CHECK(farms[0].id == "Acres.sfm" && farms[0].label == "Acres" && farms[1].id == "ZOE.SFM");
        CHECK(std::abs(farms[1].modified - int64_t(std::time(nullptr))) < 60);
    }
    // One that's gone, or was never a farm, doesn't start a new game instead.
    HeadlessSystem system;
    for (const char *name : {"GONE.SFM", "SHORT.SFM", "../ZOE.SFM"}) {
        target.resumeSave = name;
        const Error e = engine->create(system, target)->run();
        CHECK(e && e.message.find(name) != std::string::npos);
    }
}

} // namespace

static const test::Suite kSuite("simfarm.unit.saves", {{"saved farms", testSaves}});
