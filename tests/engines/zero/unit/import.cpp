// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: importing Star Wars Battlefront from its three CDs or
// an install, what's missing without them, and Verify Game Files. The
// files are made up, named as the game's are.

#include "engines/registry.h"
#include "engines/zero/swbf/detection.h"
#include "engines/zero/swbf/files.h"

#include "tests/support/installshield_writer.h"
#include "tests/support/iso_writer.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::zero;

namespace {

namespace stdfs = std::filesystem;

const char *const kProgram = "GameData/Battlefront.exe";

// A ucfb file with one chunk in it.
std::vector<uint8_t> container(uint8_t value) {
    return {'u', 'c', 'f', 'b', 12, 0, 0, 0, 'D', 'A', 'T', 'A', 4, 0, 0, 0, value, 0, 0, 0};
}

std::vector<uint8_t> read(const stdfs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The three CDs: volumes 1 and 2 on the first, 3 on the second, 4 and 5 on
// the third, the data files shared out between them, one across two CDs.
void writeCds(const stdfs::path &one, const stdfs::path &two, const stdfs::path &three) {
    std::vector<test::CabinetFile> files = {{"", "setup.bmp", {1}},
                                            {"", "LaunchBF.exe", {2, 2}},
                                            {"Install", "Launcher.xml", {3}},
                                            {"GameData", "eax.dll", {4}}};
    const size_t count = swbf::dataFiles().size();
    for (size_t i = 0; i < count; ++i) {
        std::string folder = "GameData\\Data\\_LVL_PC";
        std::string name = swbf::dataFiles()[i].name;
        if (const size_t slash = name.rfind('/'); slash != std::string::npos) {
            std::string below = name.substr(0, slash);
            std::replace(below.begin(), below.end(), '/', '\\');
            folder += "\\" + below;
            name.erase(0, slash + 1);
        }
        test::CabinetFile file{folder, name, container(uint8_t(i)), true, int(1 + i * 5 / count)};
        file.split = i + 1 < count && file.volume == 2 && int(1 + (i + 1) * 5 / count) == 3;
        files.push_back(file);
    }
    const stdfs::path data1 = one / "GameData";
    test::writeCabinet({data1, data1, two / "GameData", three / "GameData", three / "GameData"}, files,
                       {{"<Support>", 0, 0}, {"Launcher Files", 1, 2}, {"Game Files", 3, uint32_t(files.size() - 1)}});
    test::writeFile(one / "GameData/GameData/Battlefront.exe", {'M', 'Z'});
    test::writeFile(one / "Install/docs/english/readme.txt", {'h', 'i'});
    test::writeFile(one / "autorun.inf", {0});
}

const ImportPlan::File *fileOf(const ImportPlan &plan, const std::string &to) {
    const auto found =
        std::find_if(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
    return found == plan.files.end() ? nullptr : &*found;
}

// Every file the made-up setup installs, and nothing else.
void checkImported(const ImportPlan &plan, const stdfs::path &into) {
    CHECK(plan.incomplete.empty() && plan.addFolderLabel.empty());
    CHECK(plan.files.size() == swbf::dataFiles().size() + 5);
    CHECK(!fileOf(plan, "setup.bmp") && !fileOf(plan, "autorun.inf"));
    if (Error err = runImport(plan, into, nullptr))
        return test::fail(err.message);
    CHECK(read(into / kProgram) == std::vector<uint8_t>({'M', 'Z'}));
    CHECK(read(into / "LaunchBF.exe").size() == 2 && read(into / "Install/docs/english/readme.txt").size() == 2);
    for (size_t i = 0; i < swbf::dataFiles().size(); ++i)
        CHECK(read(into / (std::string(swbf::kDataFolder) + swbf::dataFiles()[i].name)) == container(uint8_t(i)));
    const MetaEngine *engine = findEngine("zero");
    const auto found = engine->detect(into);
    CHECK(found.size() == 1 && found[0].gameId == "swbf" &&
          found[0].description.find("unknown release") != std::string::npos);
    CHECK(engine->missingParts("swbf", into, {}).empty() && !engine->verifyGameFiles("swbf", into));
}

// Copies of the CDs, one after another, then all in one folder.
void testFromCopies(const stdfs::path &tmp) {
    const MetaEngine *engine = findEngine("zero");
    writeCds(tmp / "cds/1", tmp / "cds/2", tmp / "cds/3");
    std::vector<ImportPlan> plans = engine->planImport(tmp / "cds/1");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    ImportPlan &plan = plans[0];
    CHECK(plan.incomplete.find("CD 2 and CD 3") != std::string::npos && !plan.addFolderLabel.empty());
    std::string message;
    CHECK(!engine->addToImport(plan, tmp / "cds/1", message) && !message.empty());
    CHECK(engine->addToImport(plan, tmp / "cds/3", message));
    CHECK(plan.incomplete.find("CD 2") != std::string::npos && plan.incomplete.find("CD 3") == std::string::npos);
    CHECK(engine->addToImport(plan, tmp / "cds/2", message));
    checkImported(plan, tmp / "one by one");
    plans = engine->planImport(tmp / "cds");
    CHECK(plans.size() == 1);
    if (plans.size() == 1)
        checkImported(plans[0], tmp / "together");
}

std::vector<uint8_t> imageOf(const stdfs::path &cd) {
    std::vector<test::IsoEntry> entries;
    for (const auto &entry : stdfs::recursive_directory_iterator(cd))
        if (entry.is_regular_file())
            entries.push_back({entry.path().lexically_relative(cd).generic_string(), read(entry.path())});
    std::stable_sort(entries.begin(), entries.end(),
                     [](const test::IsoEntry &a, const test::IsoEntry &b) { return a.path < b.path; });
    return test::makeIsoImage(entries, "BF");
}

// The CDs' images side by side; and a later CD alone, which has no header.
void testFromImages(const stdfs::path &tmp) {
    writeCds(tmp / "1", tmp / "2", tmp / "3");
    for (const char *n : {"1", "2", "3"})
        test::writeFile(tmp / "images" / (std::string("bf") + n + ".iso"), imageOf(tmp / n));
    const MetaEngine *engine = findEngine("zero");
    CHECK(engine->planImport(tmp / "2").empty());
    const auto plans = engine->planImport(tmp / "images");
    CHECK(plans.size() == 1);
    if (plans.size() == 1)
        checkImported(plans[0], tmp / "game");
}

// An install: imported as it is, and what it lacks named.
void testFromInstall(const stdfs::path &tmp) {
    const stdfs::path dir = tmp / "install";
    test::writeFile(dir / kProgram, {'M', 'Z'});
    for (const swbf::DataFile &f : swbf::dataFiles())
        test::writeFile(dir / (std::string(swbf::kDataFolder) + f.name), container(1));
    const MetaEngine *engine = findEngine("zero");
    auto plans = engine->planImport(dir);
    CHECK(plans.size() == 1 && plans[0].incomplete.empty() && plans[0].files.size() == swbf::dataFiles().size() + 1);
    CHECK(engine->missingParts("swbf", dir, {}).empty());
    CHECK(!engine->verifyGameFiles("swbf", dir));

    const std::string core = std::string(swbf::kDataFolder) + "core.lvl";
    test::checkVerifyGameFiles("zero", "swbf", dir, core, std::string(swbf::kDataFolder) + "Common/ENG/common.lvl",
                               kProgram);
    CHECK(engine->missingParts("swbf", dir, {}).find(core) != std::string::npos);
    plans = engine->planImport(dir);
    CHECK(plans.size() == 1 && !plans[0].incomplete.empty());
}

void testNoGame(const stdfs::path &tmp) {
    test::writeFile(tmp / "GameData/other.txt", {1});
    test::writeCabinet({tmp / "GameData"}, {{"", "other.exe", {1}}}, {{"Game Files", 0, 0}});
    CHECK(findEngine("zero")->planImport(tmp).empty());
}

} // namespace

static const reluva::test::Suite kSuite("zero.unit.import", {
                                                                {"from copies of the CDs", testFromCopies},
                                                                {"from images", testFromImages},
                                                                {"from an install", testFromInstall},
                                                                {"no game", testNoGame},
                                                            });
