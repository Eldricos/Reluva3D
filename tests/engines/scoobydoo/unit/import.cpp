// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo's unit tests: importing Jinx at the Sphinx from a copy of
// its CD, the CD's image, and an install with the CD added; and an
// install not taken as it is without the CD's files.
//
//   reluva-tests scoobydoo.unit.import

#include "engines/scoobydoo/detection.h"

#include "tests/support/iso_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <fstream>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;

void touch(const stdfs::path &file) {
    stdfs::create_directories(file.parent_path());
    std::ofstream(file) << "not the game's";
}

bool copies(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
}

// The game's files as the CD's Jinx folder and an install hold them.
const char *const kGame[] = {"Scooby.exe", "Mummy.mms", "HD.MMP", "HD.MMA", "Mummy_HD.MMF"};
// The CD's root, as the GSP CD has it.
const char *const kCdRoot[] = {"Mummy.MMP",    "Mummy.MMA",   "Mummy.MMF",   "Mummy_01.MMF",
                               "Mummy_02.MMF", "TLClogo.AVI", "IBSlogo.avi", "WBlogo.AVI"};

void makeCd(const stdfs::path &cd) {
    for (const char *name : kGame)
        touch(cd / "Jinx" / name);
    for (const char *name : kCdRoot)
        touch(cd / name);
    touch(cd / "Jinx" / "wall640X480.BMP");
    touch(cd / "Play.exe");
    touch(cd / "INSTALL" / "_SETUP.EXE");
}

void makeInstall(const stdfs::path &dir) {
    for (const char *name : kGame)
        touch(dir / name);
    touch(dir / "TLCRUN.EXE");
    touch(dir / "UNINSTALL.EXE");
}

// The game's files go to the folder's top, the CD root's to cd/; the
// wallpapers, the autorun menu and the installer stay behind.
void checkWhole(const ImportPlan &plan) {
    for (const char *name : kGame)
        CHECK(copies(plan, name));
    for (const char *name : kCdRoot)
        CHECK(copies(plan, std::string(scoobydoo::kCdFolder) + name));
    CHECK(plan.files.size() == std::size(kGame) + std::size(kCdRoot));
    CHECK(plan.notes.size() == 1 && plan.notes[0].find("everything the game needs") != std::string::npos);
}

void testCd(const stdfs::path &tmp) {
    makeCd(tmp / "JINX");
    const std::vector<ImportPlan> plans = scoobydoo::planImport("scoobydoo", tmp / "JINX");
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    CHECK(plans[0].game.engineId == "scoobydoo");
    CHECK(plans[0].game.gameId == "jinx");
    CHECK(plans[0].game.description == "Scooby-Doo! Jinx at the Sphinx (unknown release)");
    checkWhole(plans[0]);
    CHECK(plans[0].incomplete.empty());

    // A copy without the first films' file is taken, saying the game won't start without it.
    stdfs::remove(tmp / "JINX" / "Mummy_01.MMF");
    const std::vector<ImportPlan> partial = scoobydoo::planImport("scoobydoo", tmp / "JINX");
    CHECK(partial.size() == 1 && partial[0].files.size() == std::size(kGame) + std::size(kCdRoot) - 1);
    CHECK(partial.size() == 1 && partial[0].notes.size() == 1 &&
          partial[0].notes[0].find("Mummy_01.MMF") != std::string::npos);
    CHECK(partial.size() == 1 && partial[0].incomplete.find("Mummy_01.MMF") != std::string::npos);
}

// An install alone lacks the CD's files, and says so; the CD added gives
// only those.
void testInstallThenCd(const stdfs::path &tmp) {
    makeInstall(tmp / "Installed");
    std::vector<ImportPlan> plans = scoobydoo::planImport("scoobydoo", tmp / "Installed");
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    ImportPlan &plan = plans[0];
    CHECK(plan.files.size() == std::size(kGame));
    CHECK(plan.notes.size() == 1 && plan.notes[0].find("Mummy.MMP") != std::string::npos);
    CHECK(plan.incomplete.find("CD") != std::string::npos);

    std::string message;
    CHECK(!scoobydoo::addToImport(plan, tmp / "Installed", message));
    CHECK(message == "its files are being copied already");
    CHECK(!scoobydoo::addToImport(plan, tmp / "nothing", message));

    makeCd(tmp / "CD");
    CHECK(scoobydoo::addToImport(plan, tmp / "CD", message));
    checkWhole(plan);
    CHECK(plan.incomplete.empty());
    CHECK(plan.files[0].from.parent_path().filename() == "Installed");
}

// The CD's image, beside nothing else: every file taken off its data
// track, and what's imported is what the disc holds.
void testImage(const stdfs::path &tmp) {
    std::vector<test::IsoEntry> files;
    uint8_t n = 0;
    for (const char *name : kGame)
        files.push_back({std::string("JINX/") + name, {n++, 0x5a}});
    for (const char *name : kCdRoot)
        files.push_back({name, {n++, 0xa5}});
    const stdfs::path folder = tmp / "image";
    stdfs::create_directories(folder);
    {
        const std::vector<uint8_t> iso = test::makeIsoImage(files, "JINX");
        std::ofstream(folder / "Jinx.iso", std::ios::binary)
            .write(reinterpret_cast<const char *>(iso.data()), std::streamsize(iso.size()));
    }
    const std::vector<ImportPlan> plans = scoobydoo::planImport("scoobydoo", folder);
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    checkWhole(plans[0]);
    const stdfs::path out = tmp / "imported";
    CHECK(!runImport(plans[0], out, nullptr));
    std::ifstream in(out / scoobydoo::kCdFolder / "Mummy_02.MMF", std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
    CHECK(bytes == std::vector<uint8_t>({uint8_t(std::size(kGame) + 4), 0xa5})); // kCdRoot[4]
    CHECK(!scoobydoo::detectGame("scoobydoo", out).empty());
}

// A folder with neither part isn't the game.
// The game plays its CD from cd/, and won't start without Mummy_01.MMF.
void testDiscsNeeded(const stdfs::path &tmp) {
    makeInstall(tmp);
    CHECK(!scoobydoo::missingParts(tmp).empty());
    touch(tmp / "cd" / "Mummy.MMP");
    CHECK(!scoobydoo::missingParts(tmp).empty());
    touch(tmp / "cd" / "mummy_01.mmf");
    CHECK(scoobydoo::missingParts(tmp).empty());
}

void testNothing(const stdfs::path &tmp) {
    touch(tmp / "Scooby.exe");
    CHECK(scoobydoo::planImport("scoobydoo", tmp).empty());
}

} // namespace

static const reluva::test::Suite kSuite("scoobydoo.unit.import",
                                        {
                                            {"CD", [](const stdfs::path &tmp) { testCd(tmp); }},
                                            {"install then CD", [](const stdfs::path &tmp) { testInstallThenCd(tmp); }},
                                            {"image", [](const stdfs::path &tmp) { testImage(tmp); }},
                                            {"discs needed", [](const stdfs::path &tmp) { testDiscsNeeded(tmp); }},
                                            {"nothing", [](const stdfs::path &tmp) { testNothing(tmp); }},
                                        });
