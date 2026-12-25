// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's unit tests: importing it from an installed folder,
// DirectX/ left out, and what the DVD gives until Reluva can unpack it.

#include "common/fs.h"
#include "engines/registry.h"

#include "tests/support/iso_writer.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace reluva;

namespace {

const MetaEngine &engine() {
    return *findEngine("stlegacy");
}

void write(const std::filesystem::path &file, const std::string &text = "not the game's") {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

std::string read(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

const ImportPlan::File *fileOf(const ImportPlan &plan, const std::string &to) {
    const auto found =
        std::find_if(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
    return found == plan.files.end() ? nullptr : &*found;
}

bool anyInDirectX(const ImportPlan &plan) {
    return std::any_of(plan.files.begin(), plan.files.end(),
                       [](const ImportPlan::File &f) { return fs::toLower(f.to).starts_with("directx/"); });
}

// A made-up install: the files detection knows, a few of the rest (a name
// with a space, an empty file), and the DirectX setup in `directX`.
void writeInstall(const std::filesystem::path &dir, const std::string &directX = "DirectX") {
    write(dir / "Legacy.exe", "a program");
    write(dir / "NetworkManager.dll", "a library");
    write(dir / "db.pak", "a database");
    write(dir / "Readme.txt", "the readme");
    write(dir / "odf/a.odf", "an object");
    write(dir / "Textures/DDS/weapon empty.dds", "a texture");
    write(dir / "odf/chunkgen/e.odf", "");
    write(dir / directX / "DXSETUP.exe", "Microsoft's");
    write(dir / directX / "dxnt.cab", "Microsoft's");
}

void writeDvd(const std::filesystem::path &dir) {
    for (const char *name : {"Data1.cab", "Data11.cab", "Star Trek Legacy.msi", "setup.exe", "Setup.ini"})
        write(dir / name);
}

// The whole folder but DirectX/, and found again once copied.
void testFromInstall(const std::filesystem::path &tmp) {
    writeInstall(tmp / "install");
    const std::vector<ImportPlan> plans = engine().planImport(tmp / "install");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    const ImportPlan &plan = plans[0];
    CHECK(plan.game.gameId == "stlegacy" && plan.game.description == "Star Trek: Legacy (unknown release)");
    CHECK(plan.incomplete.empty() && plan.addPatchLabel.empty() && plan.addFolderLabel.empty());
    CHECK(plan.languageGroup.empty() && !plan.notes.empty());
    CHECK(plan.files.size() == 7 && !anyInDirectX(plan));
    CHECK(fileOf(plan, "Textures/DDS/weapon empty.dds") && fileOf(plan, "odf/chunkgen/e.odf") &&
          fileOf(plan, "Readme.txt"));
    CHECK(plan.totalBytes() == 9 + 9 + 10 + 10 + 9 + 9);
    CHECK(!runImport(plan, tmp / "game", nullptr));
    const std::vector<DetectedGame> found = engine().detect(tmp / "game");
    CHECK(found.size() == 1 && !found.empty() && found[0].gameId == "stlegacy");
    CHECK(!std::filesystem::exists(tmp / "game/DirectX"));
    CHECK(read(tmp / "game/Textures/DDS/weapon empty.dds") == "a texture" &&
          std::filesystem::is_regular_file(tmp / "game/odf/chunkgen/e.odf"));
    CHECK(!engine().verifyGameFiles("stlegacy", tmp / "game"));
}

// DirectX/ in any case is left out, but only at the top, and only the folder.
void testDirectXInAnyCase(const std::filesystem::path &tmp) {
    writeInstall(tmp, "DIRECTX");
    write(tmp / "Shaders/directx/x.fx");
    write(tmp / "DirectX.txt");
    const std::vector<ImportPlan> plans = engine().planImport(tmp);
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    CHECK(!anyInDirectX(plans[0]) && plans[0].files.size() == 9);
    CHECK(fileOf(plans[0], "Shaders/directx/x.fx") && fileOf(plans[0], "DirectX.txt"));
}

// An unknown release is imported all the same, with a warning in its notes.
void testUnknownRelease(const std::filesystem::path &tmp) {
    writeInstall(tmp);
    const std::vector<ImportPlan> plans = engine().planImport(tmp);
    CHECK(plans.size() == 1 && !plans.empty() && plans[0].notes.size() == 2 &&
          plans[0].notes[1].find("unknown release") != std::string::npos);
}

void testNoGame(const std::filesystem::path &tmp) {
    CHECK(engine().planImport(tmp / "missing").empty());
    write(tmp / "Legacy.exe");
    write(tmp / "other.txt");
    CHECK(engine().planImport(tmp).empty());
}

// The DVD, as a folder or an image beside it: recognised, and waiting for
// the installed folder, as Reluva can't unpack its cabinets yet. The image
// is found by its long names in the primary volume, as the one seen has
// them, or in Joliet's, beside 8.3 ones.
void testDvd(const std::filesystem::path &tmp) {
    writeDvd(tmp / "dvd");
    test::writeFile(
        tmp / "image/stl.iso",
        test::makeIsoImage({{"Data1.cab", {1}}, {"Data11.cab", {2}}, {"Star Trek Legacy.msi", {3}}, {"setup.exe", {4}}},
                           "Star Trek Legacy"));
    test::writeFile(tmp / "joliet/stl.iso",
                    test::makeJolietIsoImage({{"DATA1.CAB", {1}}, {"DATA11.CAB", {2}}, {"STARTR~1.MSI", {3}}},
                                             {"Data1.cab", "Data11.cab", "Star Trek Legacy.msi"}, "STL"));
    writeInstall(tmp / "install");
    for (const char *source : {"dvd", "image", "joliet"}) {
        CHECK(engine().detect(tmp / source).empty());
        std::vector<ImportPlan> plans = engine().planImport(tmp / source);
        CHECK(plans.size() == 1);
        if (plans.size() != 1)
            continue;
        ImportPlan &plan = plans[0];
        CHECK(plan.game.gameId == "stlegacy" && plan.files.empty() && !plan.incomplete.empty() && !plan.notes.empty());
        CHECK(plan.addPatchLabel.empty() && plan.addFolderLabel == "Add Installed Game...");
        std::string message;
        CHECK(!engine().addToImport(plan, tmp / "dvd", message) &&
              message.find("installed folder") != std::string::npos);
        CHECK(!engine().addToImport(plan, tmp / "install/Legacy.exe", message) &&
              message.find("patches") != std::string::npos);
        CHECK(engine().addToImport(plan, tmp / "install", message));
        CHECK(plan.files.size() == 7 && plan.incomplete.empty() && plan.addFolderLabel.empty() &&
              plan.game.description == "Star Trek: Legacy (unknown release)");
        CHECK(!engine().addToImport(plan, tmp / "install", message) && message.find("already") != std::string::npos);
    }
    // The DVD's names alone, the cabinets missing, aren't the DVD.
    write(tmp / "msi/Star Trek Legacy.msi");
    CHECK(engine().planImport(tmp / "msi").empty());
}

} // namespace

static const reluva::test::Suite kSuite("stlegacy.unit.import", {
                                                                    {"from an install", testFromInstall},
                                                                    {"DirectX in any case", testDirectXInAnyCase},
                                                                    {"unknown release", testUnknownRelease},
                                                                    {"no game", testNoGame},
                                                                    {"the DVD", testDvd},
                                                                });
