// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director's unit tests: importing Battlegammon from its CD, an image of it
// or an install, what it asks for without the CD, and checking its files.

#include "common/stream.h"
#include "engines/director/detection.h"
#include "engines/registry.h"

#include "tests/engines/director/install.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <algorithm>

using namespace reluva;

namespace {

const char *const kManual = "Battlegammonmanual.PDF";

const ImportPlan::File *fileOf(const ImportPlan &plan, const std::string &to) {
    const auto found =
        std::find_if(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
    return found == plan.files.end() ? nullptr : &*found;
}

void writeInstall(const std::filesystem::path &dir) {
    test::writeFile(dir / kManual, {'%'});
    test::writeFile(dir / "BG01.ICO", {1});
    test::writeFile(dir / "AREAD32.txt", {1});
}

/** What the import leaves plays from its folder, and each file is the CD's. */
void checkImported(const std::filesystem::path &dir) {
    const MetaEngine *engine = findEngine("director");
    const auto found = engine->detect(dir);
    CHECK(found.size() == 1 && found[0].description == "Battlegammon (unknown release)");
    CHECK(engine->missingParts(director::kBattlegammonId, dir, {}).empty());
    CHECK(!engine->verifyGameFiles(director::kBattlegammonId, dir));
    for (const test::IsoEntry &file : director::test::cdFiles()) {
        std::vector<uint8_t> copy;
        const bool copied = readFile(test::findInAnyCase(dir, file.path), copy);
        CHECK(copied == director::takenByImport(file.path));
        CHECK(!copied || copy == file.data);
    }
    std::vector<uint8_t> manual;
    CHECK(readFile(dir / kManual, manual) && manual == director::test::kManualBytes);
}

void testFromCd(const std::filesystem::path &tmp) {
    director::test::writeCd(tmp / "cd");
    CHECK(findEngine("director")->detect(tmp / "cd").size() == 1);
    const std::vector<ImportPlan> plans = findEngine("director")->planImport(tmp / "cd");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    CHECK(plans[0].incomplete.empty() && plans[0].addFolderLabel.empty() && plans[0].addPatchLabel.empty());
    // The game's own, the help, the icon and the manual.
    CHECK(plans[0].files.size() == director::test::kGameFiles + 3);
    CHECK(!runImport(plans[0], tmp / "game", nullptr));
    checkImported(tmp / "game");
}

void testFromImage(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "images");
    test::writeFile(tmp / "images/disc.iso", test::makeIsoImage(director::test::cdFiles(), "696BATGAM_BGS"));
    // The folder with the image, or the image itself.
    for (const char *source : {"images", "images/disc.iso"}) {
        const std::vector<ImportPlan> plans = findEngine("director")->planImport(tmp / source);
        CHECK(plans.size() == 1);
        if (plans.size() != 1)
            return;
        CHECK(plans[0].incomplete.empty() && plans[0].game.description == "Battlegammon (unknown release)");
        CHECK(fileOf(plans[0], "Xtras/Notify.x32") && fileOf(plans[0], "Xtras/Notify.x32")->disc);
        const std::filesystem::path game = tmp / ("game" + std::to_string(std::string(source).size()));
        CHECK(!runImport(plans[0], game, nullptr));
        checkImported(game);
    }
}

// Setup copies the manual alone: found, but not to be played from there.
void testFromInstall(const std::filesystem::path &tmp) {
    writeInstall(tmp / "install");
    director::test::writeCd(tmp / "cd");
    const MetaEngine *engine = findEngine("director");
    const auto found = engine->detect(tmp / "install");
    CHECK(found.size() == 1 && found[0].description.find("without its CD") != std::string::npos);
    CHECK(engine->missingParts(director::kBattlegammonId, tmp / "install", {}).find("CD") != std::string::npos);
    std::vector<ImportPlan> plans = engine->planImport(tmp / "install");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    ImportPlan &plan = plans[0];
    CHECK(plan.files.size() == 2 && !plan.incomplete.empty() && !plan.addFolderLabel.empty());
    std::string message;
    CHECK(!engine->addToImport(plan, tmp / "nothing", message) && !message.empty());
    CHECK(engine->addToImport(plan, tmp / "cd", message));
    CHECK(plan.incomplete.empty() && plan.files.size() == director::test::kGameFiles + 3);
    CHECK(plan.game.description == "Battlegammon (unknown release)");
    // The install's manual, which the plan had first.
    CHECK(fileOf(plan, kManual) && !fileOf(plan, kManual)->contents);
    CHECK(!engine->addToImport(plan, tmp / "cd", message));
}

// A copy of the CD that lacks some files isn't played either, and says which.
void testPartOfCd(const std::filesystem::path &tmp) {
    director::test::writeCd(tmp);
    std::filesystem::remove(tmp / "AVI/gothic.avi");
    const MetaEngine *engine = findEngine("director");
    std::string missing = engine->missingParts(director::kBattlegammonId, tmp, {});
    CHECK(missing.find("AVI/gothic.avi.") != std::string::npos);
    std::filesystem::remove(tmp / "Dice.cxt");
    std::filesystem::remove(tmp / "3drGothic.cfg");
    missing = engine->missingParts(director::kBattlegammonId, tmp, {});
    CHECK(missing.find("Dice.cxt and 2 more.") != std::string::npos);
    const std::vector<ImportPlan> plans = engine->planImport(tmp);
    CHECK(plans.size() == 1 && plans[0].incomplete == missing);
}

// A damaged installer costs the manual, no more.
void testNoManual(const std::filesystem::path &tmp) {
    director::test::writeCd(tmp);
    test::writeFile(tmp / "_SETUP.1", {1, 2, 3});
    const std::vector<ImportPlan> plans = findEngine("director")->planImport(tmp);
    CHECK(plans.size() == 1 && plans[0].incomplete.empty() && !fileOf(plans[0], kManual));
}

void testNoGame(const std::filesystem::path &tmp) {
    test::writeFile(tmp / "other.dxr", director::test::makeMovieFile("MV93", {}));
    test::writeFile(tmp / "BG01.ICO", {1});
    CHECK(findEngine("director")->planImport(tmp).empty());
}

void testLeftBehind() {
    CHECK(director::takenByImport("BATTLEGAMMON.DXR") && director::takenByImport("Avi/Gothic.AVI") &&
          director::takenByImport("xtras/notify.X32;1"));
    CHECK(director::takenByImport("Battlegammon.bbg") && director::takenByImport("BG HELP.CNT"));
    CHECK(!director::takenByImport("Battlegammon.exe") && !director::takenByImport("Xtras/MIX32.X32") &&
          !director::takenByImport("_SETUP.1"));
    CHECK(!director::takenByImport("Other/movie.dxr") && !director::takenByImport("register.AVI"));
}

void testVerify(const std::filesystem::path &tmp) {
    for (const char *damaged : {"dGOL.cxt", "AVI/canyon.avi", "2drDesert.cfg", "Xtras/Notify.x32"}) {
        director::test::writeCd(tmp);
        test::checkVerifyGameFiles("director", director::kBattlegammonId, tmp, "End.dxr", damaged, "Start.dxr");
    }
    // A film copied only in part.
    director::test::writeCd(tmp);
    director::test::Bytes film = director::test::makeFilm();
    film.resize(film.size() - 4);
    test::writeFile(tmp / "AVI/canyon.avi", film);
    const Error err = findEngine("director")->verifyGameFiles(director::kBattlegammonId, tmp);
    CHECK(err && err.message.find("AVI/canyon.avi: is cut short") != std::string::npos);
}

} // namespace

static const reluva::test::Suite kSuite("director.unit.import",
                                        {
                                            {"from the CD", testFromCd},
                                            {"from an image", testFromImage},
                                            {"from an install", testFromInstall},
                                            {"part of the CD", testPartOfCd},
                                            {"without the manual", testNoManual},
                                            {"no game", testNoGame},
                                            {"left behind", [](const std::filesystem::path &) { testLeftBehind(); }},
                                            {"verify", testVerify},
                                        });
