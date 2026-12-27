// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's unit tests: importing it from an installed folder or
// from its DVD (made up here), DirectX/ left out.

#include "common/fs.h"
#include "engines/registry.h"

#include "tests/engines/stlegacy/fixtures.h"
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

// A DVD of the right names with nothing of the setup in them.
void writeJunkDvd(const std::filesystem::path &dir) {
    for (const char *name : {"Data1.cab", "Data11.cab", "Star Trek Legacy.msi", "setup.exe", "Setup.ini"})
        write(dir / name);
}

std::vector<test::IsoEntry> dvdEntries(bool known = true) {
    std::vector<test::IsoEntry> out;
    for (auto &[name, bytes] : stlegacy::testing::makeDvd(known))
        out.push_back({name, bytes});
    return out;
}

void writeDvd(const std::filesystem::path &dir, bool known = true) {
    for (const test::IsoEntry &e : dvdEntries(known))
        test::writeFile(dir / e.path, e.data);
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

// The DVD, as a folder, as an image or a folder holding one: its files out
// of its setup's cabinets, laid out as the setup installs them, DirectX/
// left out. The image is read by its long names in the primary volume, as
// the one seen has them, or in Joliet's, beside 8.3 ones.
void testDvd(const std::filesystem::path &tmp) {
    writeDvd(tmp / "dvd");
    test::writeFile(tmp / "image/stl.iso", test::makeIsoImage(dvdEntries(), "Star Trek Legacy"));
    std::vector<test::IsoEntry> shortNames = dvdEntries();
    std::vector<std::string> longNames;
    for (size_t i = 0; i < shortNames.size(); ++i) {
        longNames.push_back(shortNames[i].path);
        shortNames[i].path = "FILE" + std::to_string(i) + ".DAT";
    }
    test::writeFile(tmp / "joliet/stl.iso", test::makeJolietIsoImage(shortNames, longNames, "STL"));
    writeInstall(tmp / "install");
    const std::vector<stlegacy::testing::DvdFile> files = stlegacy::testing::dvdFiles();
    for (const std::string source : {"dvd", "image", "joliet", "image/stl.iso"}) {
        CHECK(engine().detect(tmp / source).empty());
        std::vector<ImportPlan> plans = engine().planImport(tmp / source);
        CHECK(plans.size() == 1);
        if (plans.size() != 1)
            continue;
        ImportPlan &plan = plans[0];
        CHECK(plan.game.gameId == "stlegacy" && plan.game.description == "Star Trek: Legacy (English 1.0)" &&
              plan.game.language == "en" && plan.cabinetSet);
        CHECK(plan.incomplete.empty() && plan.addPatchLabel.empty() && plan.addFolderLabel.empty() &&
              plan.notes.size() == 1);
        // In the cabinets' order, which is the setup's, and DirectX's left out.
        CHECK(plan.files.size() == files.size() - 2 && !anyInDirectX(plan));
        for (size_t i = 0; i < plan.files.size(); ++i)
            CHECK(plan.files[i].cabinetSetFile &&
                  (i == 0 || *plan.files[i].cabinetSetFile > *plan.files[i - 1].cabinetSetFile));
        CHECK(plan.files.size() > 2 && plan.files[2].to == "animations/STL_intro.bik");
        std::string message;
        CHECK(!engine().addToImport(plan, tmp / "install", message) && message.find("DVD") != std::string::npos);
        CHECK(!engine().addToImport(plan, tmp / "install/Legacy.exe", message) &&
              message.find("patches") != std::string::npos);
        const std::filesystem::path game = tmp / "game" / std::filesystem::path(source).filename();
        CHECK(!runImport(plan, game, nullptr));
        for (const stlegacy::testing::DvdFile &f : files)
            CHECK(f.path.starts_with("DirectX/") ? !std::filesystem::exists(game / f.path)
                                                 : read(game / f.path) == f.text);
        CHECK(!std::filesystem::exists(game / "DirectX") && !std::filesystem::exists(game / "Database"));
        const std::vector<DetectedGame> found = engine().detect(game);
        CHECK(found.size() == 1 && !found.empty() && found[0].description == "Star Trek: Legacy (unknown release)");
        CHECK(!engine().verifyGameFiles("stlegacy", game));
    }
}

// Another product's DVD is imported as an unknown release, and said to be one.
void testOtherDvd(const std::filesystem::path &tmp) {
    writeDvd(tmp, false);
    const std::vector<ImportPlan> plans = engine().planImport(tmp);
    CHECK(plans.size() == 1 && !plans.empty() && plans[0].game.description == "Star Trek: Legacy (unknown release)" &&
          plans[0].game.language.empty() && plans[0].notes.size() == 2 && plans[0].files.size() == 10);
}

// A DVD whose setup can't be read waits for the installed folder, and
// says why; a cabinet damaged since the plan stops the import.
void testDvdNotRead(const std::filesystem::path &tmp) {
    writeJunkDvd(tmp / "junk");
    writeDvd(tmp / "half");
    std::filesystem::remove(tmp / "half/Data11.cab");
    writeInstall(tmp / "install");
    for (const char *source : {"junk", "half"}) {
        std::vector<ImportPlan> plans = engine().planImport(tmp / source);
        CHECK(plans.size() == 1);
        if (plans.size() != 1)
            continue;
        ImportPlan &plan = plans[0];
        CHECK(plan.game.gameId == "stlegacy" && plan.files.empty() && !plan.cabinetSet && !plan.incomplete.empty() &&
              plan.notes.size() == 1);
        CHECK(plan.addPatchLabel.empty() && plan.addFolderLabel == "Add Installed Game...");
        std::string message;
        CHECK(!engine().addToImport(plan, tmp / "junk", message) &&
              message.find("installed folder") != std::string::npos);
        CHECK(engine().addToImport(plan, tmp / "install", message));
        CHECK(plan.files.size() == 7 && plan.incomplete.empty() && plan.addFolderLabel.empty() &&
              plan.game.description == "Star Trek: Legacy (unknown release)");
        CHECK(!engine().addToImport(plan, tmp / "install", message) && message.find("already") != std::string::npos);
    }
    CHECK(engine().planImport(tmp / "half")[0].notes[0].find("Data11.cab") != std::string::npos);
    // The DVD's names alone, the cabinets missing, aren't the DVD.
    write(tmp / "msi/Star Trek Legacy.msi");
    CHECK(engine().planImport(tmp / "msi").empty());

    writeDvd(tmp / "dvd");
    const std::vector<ImportPlan> plans = engine().planImport(tmp / "dvd");
    CHECK(plans.size() == 1 && !plans.empty() && plans[0].files.size() == 10);
    std::vector<uint8_t> cabinet = stlegacy::testing::makeDvd()[2].second;
    cabinet[cabinet.size() - 3] ^= 0x40;
    test::writeFile(tmp / "dvd/Data11.cab", cabinet);
    CHECK(!plans.empty() && runImport(plans[0], tmp / "game", nullptr));
    CHECK(!std::filesystem::exists(tmp / "game/Legacy.exe"));
}

} // namespace

static const reluva::test::Suite kSuite("stlegacy.unit.import", {
                                                                    {"from an install", testFromInstall},
                                                                    {"DirectX in any case", testDirectXInAnyCase},
                                                                    {"unknown release", testUnknownRelease},
                                                                    {"no game", testNoGame},
                                                                    {"the DVD", testDvd},
                                                                    {"another DVD", testOtherDvd},
                                                                    {"a DVD not read", testDvdNotRead},
                                                                });
