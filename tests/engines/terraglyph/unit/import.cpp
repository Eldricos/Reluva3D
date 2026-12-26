// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// TerraGlyph's unit tests: importing Phantom of the Knight from a copy of
// its CD, the CD's image, and an install with the CD added.
//
//   reluva-tests terraglyph.unit.import

#include "engines/terraglyph/detection.h"

#include "tests/support/iso_writer.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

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

// What the installer copies, from the CD's scooby folder.
const char *const kGame[] = {"Scooby.exe", "binkw32.dll", "object.ini"};
// The rest of the CD's scooby folder that the game reads, as the GSP CD
// has it (a few of its 56 films).
const char *const kCdGame[] = {"MUSIC.DAT",  "SFX.DAT", "VOICE.DAT", "TGIFILE.ART",
                               "SCOOBY.ENG", "BK.001",  "BK.025",    "BK.067"};

void makeCd(const stdfs::path &cd) {
    for (const char *name : kGame)
        touch(cd / "scooby" / name);
    for (const char *name : kCdGame)
        touch(cd / "scooby" / name);
    touch(cd / "phantom.cd");
    touch(cd / "Play.exe");
    touch(cd / "messagemate" / "Scoobymm.exe");
    touch(cd / "INSTALL" / "_Setup.exe");
}

void makeInstall(const stdfs::path &dir) {
    for (const char *name : kGame)
        touch(dir / name);
    touch(dir / "TLCRUN.EXE");
    touch(dir / "UNINSTALL.EXE");
}

// The program's files go to the folder's top, the CD's to cd/, with its
// scooby folder's under cd/Scooby/; the launcher, the installer and
// MessageMate stay behind.
void checkWhole(const ImportPlan &plan) {
    const std::string game = std::string(terraglyph::kCdFolder) + "Scooby/";
    for (const char *name : kGame)
        CHECK(copies(plan, name));
    for (const char *name : kCdGame)
        CHECK(copies(plan, game + name));
    CHECK(copies(plan, game + "object.ini"));
    CHECK(copies(plan, std::string(terraglyph::kCdFolder) + "Phantom.CD"));
    CHECK(plan.files.size() == std::size(kGame) + std::size(kCdGame) + 2);
    CHECK(plan.notes.size() == 1 && plan.notes[0].find("everything the game needs") != std::string::npos);
    CHECK(plan.incomplete.empty());
}

void testCd(const stdfs::path &tmp) {
    makeCd(tmp / "PHANTOM");
    const std::vector<ImportPlan> plans = terraglyph::planImport("terraglyph", tmp / "PHANTOM");
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    CHECK(plans[0].game.engineId == "terraglyph");
    CHECK(plans[0].game.gameId == "phantom");
    CHECK(plans[0].game.description == "Scooby-Doo! Phantom of the Knight (unknown release)");
    checkWhole(plans[0]);
}

// An install alone lacks the CD's files, and says so; the CD added gives
// only those.
void testInstallThenCd(const stdfs::path &tmp) {
    makeInstall(tmp / "Installed");
    std::vector<ImportPlan> plans = terraglyph::planImport("terraglyph", tmp / "Installed");
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    ImportPlan &plan = plans[0];
    CHECK(plan.files.size() == std::size(kGame));
    CHECK(plan.notes.size() == 1 && plan.notes[0].find("pictures, sounds and films") != std::string::npos);
    CHECK(plan.incomplete.find("CD") != std::string::npos);

    std::string message;
    CHECK(!terraglyph::addToImport(plan, tmp / "Installed", message));
    CHECK(message == "its files are being copied already");
    CHECK(!terraglyph::addToImport(plan, tmp / "nothing", message));

    makeCd(tmp / "CD");
    CHECK(terraglyph::addToImport(plan, tmp / "CD", message));
    checkWhole(plan);
    CHECK(plan.files[0].from.parent_path().filename() == "Installed");
}

// The CD's image, beside nothing else: every file taken off its data
// track, and what's imported is what the disc holds.
void testImage(const stdfs::path &tmp) {
    std::vector<test::IsoEntry> files;
    uint8_t n = 0;
    for (const char *name : kGame)
        files.push_back({std::string("SCOOBY/") + name, {n++, 0x5a}});
    for (const char *name : kCdGame)
        files.push_back({std::string("SCOOBY/") + name, {n++, 0xa5}});
    files.push_back({"PHANTOM.CD", {}});
    const stdfs::path folder = tmp / "image";
    stdfs::create_directories(folder);
    {
        const std::vector<uint8_t> iso = test::makeIsoImage(files, "PHANTOM");
        std::ofstream(folder / "Phantom.iso", std::ios::binary)
            .write(reinterpret_cast<const char *>(iso.data()), std::streamsize(iso.size()));
    }
    const std::vector<ImportPlan> plans = terraglyph::planImport("terraglyph", folder);
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    checkWhole(plans[0]);
    const stdfs::path out = tmp / "imported";
    CHECK(!runImport(plans[0], out, nullptr));
    std::ifstream in(out / terraglyph::kCdFolder / "Scooby" / "TGIFILE.ART", std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
    CHECK(bytes == std::vector<uint8_t>({uint8_t(std::size(kGame) + 3), 0xa5})); // kCdGame[3]
    CHECK(!terraglyph::detectGame("terraglyph", out).empty());
}

// A copy of the CD without the file at its root that the program finds
// its drive by isn't the CD: its scooby folder is taken as an install,
// and the CD is still asked for.
void testNoMarker(const stdfs::path &tmp) {
    makeCd(tmp / "copy");
    stdfs::remove(tmp / "copy" / "phantom.cd");
    const std::vector<ImportPlan> plans = terraglyph::planImport("terraglyph", tmp / "copy");
    CHECK(plans.size() == 1 && plans[0].files.size() == std::size(kGame));
    CHECK(plans.size() == 1 && plans[0].incomplete.find("CD") != std::string::npos);
}

// The program alone isn't the game.
void testNothing(const stdfs::path &tmp) {
    touch(tmp / "alone" / "Scooby.exe");
    CHECK(terraglyph::planImport("terraglyph", tmp / "alone").empty());
}

} // namespace

// An install left without its CD isn't one the game can be played from;
// with the CD's marker and pictures in its cd folder, it is.
void testMissingParts(const stdfs::path &tmp) {
    makeInstall(tmp);
    CHECK(!terraglyph::missingParts(tmp).empty());
    touch(tmp / "cd" / "Phantom.CD");
    CHECK(!terraglyph::missingParts(tmp).empty());
    touch(tmp / "cd" / "Scooby" / "TGIFILE.ART");
    CHECK(terraglyph::missingParts(tmp).empty());
}

// A made-up import, of an unknown release as its files aren't the GSP
// CD's: each file every release has is asked for.
void testVerify(const stdfs::path &tmp) {
    makeInstall(tmp);
    touch(tmp / "cd" / "Phantom.CD");
    for (const char *name : kCdGame)
        touch(tmp / "cd" / "Scooby" / name);
    touch(tmp / "cd" / "Scooby" / "object.ini");
    test::checkVerifyGameFiles("terraglyph", "phantom", tmp, "cd/Scooby/VOICE.DAT");
}

static const reluva::test::Suite kSuite("terraglyph.unit.import",
                                        {
                                            {"CD", [](const stdfs::path &tmp) { testCd(tmp); }},
                                            {"install then CD", [](const stdfs::path &tmp) { testInstallThenCd(tmp); }},
                                            {"image", [](const stdfs::path &tmp) { testImage(tmp); }},
                                            {"no marker", [](const stdfs::path &tmp) { testNoMarker(tmp); }},
                                            {"nothing", [](const stdfs::path &tmp) { testNothing(tmp); }},
                                            {"missing parts", [](const stdfs::path &tmp) { testMissingParts(tmp); }},
                                            {"verify", [](const stdfs::path &tmp) { testVerify(tmp); }},
                                        });
