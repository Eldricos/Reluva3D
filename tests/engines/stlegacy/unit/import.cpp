// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's unit tests: importing it from an installed folder or
// from its DVD (made up here), DirectX/ left out, and the patches (made up
// too) applied as it's copied.

#include "common/fs.h"
#include "engines/registry.h"

#include "tests/engines/stlegacy/fixtures.h"
#include "tests/support/damage.h"
#include "tests/support/iso_writer.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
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
        CHECK(plan.incomplete.empty() && !plan.addPatchLabel.empty() && plan.addFolderLabel.empty() &&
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
              message.find("official patches") != std::string::npos);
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
        test::writeFile(tmp / "patch.exe", stlegacy::testing::makePatch("1.1"));
        CHECK(!engine().addToImport(plan, tmp / "patch.exe", message) && message.find("first") != std::string::npos);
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

// Each file a made-up patch installs, in `game`, as the patch has it: in
// the DVD's spelling of its folder, or with `asSetup` the patch's.
void checkPatched(const std::filesystem::path &game, const std::string &version, bool asSetup = false) {
    for (const stlegacy::testing::PatchFile &f : stlegacy::testing::patchFiles(version)) {
        const std::string path = asSetup && f.path.starts_with("odf/") ? "ODF/" + f.path.substr(4) : f.path;
        CHECK(read(game / path) == f.text);
    }
}

// Either patch, or both in order, over the DVD's files or an install's,
// or over an imported game as Apply Patch does it.
void testPatches(const std::filesystem::path &tmp) {
    using stlegacy::testing::makePatch;
    writeDvd(tmp / "dvd");
    test::writeFile(tmp / "STL_patch_v1.1.exe", makePatch("1.1"));
    test::writeFile(tmp / "STLegacyv1.2.exe", makePatch("1.2"));
    const std::vector<stlegacy::testing::DvdFile> dvd = stlegacy::testing::dvdFiles();
    const std::vector<std::vector<std::string>> orders = {
        {"STL_patch_v1.1.exe"}, {"STLegacyv1.2.exe"}, {"STL_patch_v1.1.exe", "STLegacyv1.2.exe"}};
    for (size_t o = 0; o < orders.size(); ++o) {
        std::vector<ImportPlan> plans = engine().planImport(tmp / "dvd");
        CHECK(plans.size() == 1);
        if (plans.size() != 1)
            continue;
        ImportPlan &plan = plans[0];
        std::string message;
        for (const std::string &patch : orders[o])
            CHECK(engine().addToImport(plan, tmp / patch, message));
        const std::string version = orders[o].back() == "STLegacyv1.2.exe" ? "1.2" : "1.1";
        CHECK(plan.game.description == "Star Trek: Legacy (English " + version + ")");
        CHECK(plan.notes.size() == 1 + orders[o].size() && plan.notes.back().find(version) != std::string::npos);
        // 1.2 is the last: none is offered after it.
        CHECK(plan.addPatchLabel.empty() == (version == "1.2"));
        // Over the DVD's files, not beside them, in the DVD's spelling of their folders.
        CHECK(std::count_if(plan.files.begin(), plan.files.end(),
                            [](const ImportPlan::File &f) { return fs::toLower(f.to) == "legacy.exe"; }) == 1);
        CHECK(fileOf(plan, "odf/ships/b.odf") && !fileOf(plan, "ODF/ships/b.odf"));
        const std::filesystem::path game = tmp / ("game" + std::to_string(o));
        CHECK(!runImport(plan, game, nullptr));
        checkPatched(game, version);
        CHECK(read(game / "db.pak") == "a database" && !std::filesystem::exists(game / "ODF"));
        if (version == "1.1")
            CHECK(read(game / "NetworkManager.dll") == "a library" && !std::filesystem::exists(game / "Notes.txt"));
        // 1.1 after 1.2, or a patch twice, adds nothing.
        CHECK(!engine().addToImport(plan, tmp / "STL_patch_v1.1.exe", message) &&
              message.find("already") != std::string::npos);
    }

    // Over an install of an unknown release, and Apply Patch over an
    // imported game: a plan of the patch's files alone, the game's release
    // found as detection finds it, the folders spelt as the patch has them
    // (the real ones spell them as 1.0 does).
    writeInstall(tmp / "install");
    std::vector<ImportPlan> plans = engine().planImport(tmp / "install");
    std::string message;
    CHECK(!plans.empty() && !engine().addToImport(plans[0], tmp / "STLegacyv1.2.exe", message) &&
          message.find("English") != std::string::npos);
    ImportPlan apply;
    apply.game = {"stlegacy", "stlegacy", "Star Trek: Legacy (English 1.0)", "en", "windows"};
    CHECK(engine().addToImport(apply, tmp / "STLegacyv1.2.exe", message));
    CHECK(apply.files.size() == stlegacy::testing::patchFiles("1.2").size());
    CHECK(!runImport(apply, tmp / "game0", nullptr));
    checkPatched(tmp / "game0", "1.2", true);
    CHECK(read(tmp / "game0/db.pak") == "a database");
}

// A patch damaged, of another product, or not a patch at all, is refused
// and leaves the plan as it was.
void testPatchRefused(const std::filesystem::path &tmp) {
    using stlegacy::testing::PatchFaults;
    writeDvd(tmp / "dvd");
    std::vector<ImportPlan> plans = engine().planImport(tmp / "dvd");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    ImportPlan &plan = plans[0];
    const size_t files = plan.files.size();
    const std::vector<std::pair<PatchFaults, std::string>> faults = {
        {{true, false, false}, "knows"}, {{false, true, false}, "damaged"}, {{false, false, true}, "Data1.cab"}};
    std::string message;
    for (const auto &[fault, why] : faults) {
        test::writeFile(tmp / "patch.exe", stlegacy::testing::makePatch("1.1", fault));
        CHECK(!engine().addToImport(plan, tmp / "patch.exe", message) && message.find(why) != std::string::npos);
    }
    std::vector<uint8_t> bytes = stlegacy::testing::makePatch("1.2");
    test::writeFile(tmp / "cut.exe", std::vector<uint8_t>(bytes.begin(), bytes.end() - 100));
    test::writeFile(tmp / "program.exe", std::vector<uint8_t>(bytes.begin(), bytes.begin() + 0x1000));
    for (const char *name : {"cut.exe", "program.exe"})
        CHECK(!engine().addToImport(plan, tmp / name, message) && message.find("patch") != std::string::npos);
    test::eachDamaged(bytes, 300, [&](const std::vector<uint8_t> &copy) {
        test::writeFile(tmp / "damaged.exe", copy);
        ImportPlan p = plan;
        std::string m;
        static_cast<void>(engine().addToImport(p, tmp / "damaged.exe", m));
    });
    CHECK(plan.files.size() == files && plan.game.description == "Star Trek: Legacy (English 1.0)");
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
                                                                    {"patches", testPatches},
                                                                    {"patches refused", testPatchRefused},
                                                                });
