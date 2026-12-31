// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LithTech's unit tests: importing Mini Golf Master 2 from an install, its
// CD's installer, and images of the CD.
//
//   reluva-tests lithtech.unit.import

#include "engines/lithtech/detection.h"

#include "tests/engines/lithtech/made_up_game.h"
#include "tests/support/iso_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;

std::vector<uint8_t> bytesOf(const stdfs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// The CD's installer: the game's files in capitals, without folders, after
// a program of its own.
std::vector<uint8_t> makeInstaller() {
    std::vector<test::ZipFile> files = test::makeGameFiles();
    files.push_back({"instructions.htm", test::toBytes("how to play"), {}});
    files.insert(files.begin(), {"UNWISE.EXE", std::vector<uint8_t>(2000, 0x5a), {}});
    for (test::ZipFile &file : files)
        std::transform(file.name.begin(), file.name.end(), file.name.begin(),
                       [](unsigned char c) { return char(std::toupper(c)); });
    return test::buildZip(files);
}

// Runs the one plan for `source`, and checks what it makes: the game's
// files at the top, whole, and nothing else.
void checkImport(const stdfs::path &source, const stdfs::path &out) {
    const std::vector<ImportPlan> plans = lithtech::planImport("lithtech", source);
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    CHECK(plans[0].game.engineId == "lithtech" && plans[0].game.gameId == lithtech::kMgm2Id);
    CHECK(plans[0].incomplete.empty());
    const Error err = runImport(plans[0], out, nullptr);
    CHECK(!err);
    const std::vector<test::ZipFile> files = test::makeGameFiles();
    for (const test::ZipFile &file : files)
        CHECK(bytesOf(out / file.name) == file.data);
    CHECK(bytesOf(out / "instructions.htm") == test::toBytes("how to play"));
    CHECK(size_t(std::distance(stdfs::directory_iterator(out), {})) == files.size() + 1);
    CHECK(lithtech::detectGame("lithtech", out).size() == 1);
}

void testInstall(const stdfs::path &tmp) {
    test::makeInstall(tmp / "MiniGolf");
    checkImport(tmp / "MiniGolf", tmp / "whole");
    // The folder of the programs, chosen instead of the install's own.
    checkImport(tmp / "MiniGolf" / "Game", tmp / "inner");
}

void testInstaller(const stdfs::path &tmp) {
    test::writeFile(tmp / "cd" / "setup.EXE", makeInstaller());
    checkImport(tmp / "cd", tmp / "folder");
    checkImport(tmp / "cd" / "setup.EXE", tmp / "file");
}

// An image of the CD, chosen itself or by its folder: of bare sectors, and
// of raw ones, where the installer's bytes don't run on.
void testImage(const stdfs::path &tmp) {
    const std::vector<uint8_t> installer = makeInstaller();
    CHECK(installer.size() > 2048);
    test::writeFile(tmp / "iso" / "other.iso", test::makeIsoImage({{"SETUP.EXE", test::toBytes("not it")}}, "OTHER"));
    test::writeFile(tmp / "iso" / "the game.iso", test::makeIsoImage({{"SETUP.EXE", installer}}, "MGM2"));
    checkImport(tmp / "iso", tmp / "folder");
    checkImport(tmp / "iso" / "the game.iso", tmp / "file");

    test::writeFile(tmp / "raw" / "cd.bin", test::makeIsoImage({{"SETUP.EXE", installer}}, "MGM2", true));
    test::writeFile(tmp / "raw" / "cd.cue",
                    test::toBytes("FILE \"cd.bin\" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n"));
    checkImport(tmp / "raw" / "cd.cue", tmp / "cue");
}

// A copy that lacks files says which, and waits.
void testIncomplete(const stdfs::path &tmp) {
    test::makeInstall(tmp);
    stdfs::remove(tmp / "Game" / "d3d.ren");
    const std::vector<ImportPlan> plans = lithtech::planImport("lithtech", tmp);
    CHECK(plans.size() == 1 && plans[0].incomplete.find("d3d.ren") != std::string::npos &&
          plans[0].incomplete.find("client.exe") == std::string::npos);
}

// A damaged installer isn't imported: each file's CRC is checked.
void testDamaged(const stdfs::path &tmp) {
    std::vector<uint8_t> installer = makeInstaller();
    const std::vector<uint8_t> text = test::toBytes("made-up d3d.ren");
    const auto at = std::search(installer.begin(), installer.end(), text.begin(), text.end());
    CHECK(at != installer.end());
    if (at == installer.end())
        return;
    *at = 'X';
    test::writeFile(tmp / "cd" / "setup.exe", installer);
    const std::vector<ImportPlan> plans = lithtech::planImport("lithtech", tmp / "cd");
    CHECK(plans.size() == 1 && runImport(plans[0], tmp / "out", nullptr));
    CHECK(!stdfs::exists(tmp / "out" / "client.exe"));
}

// Another game's installer, and a folder with none, are nothing to import.
void testNothing(const stdfs::path &tmp) {
    CHECK(lithtech::planImport("lithtech", tmp).empty());
    CHECK(lithtech::planImport("lithtech", tmp / "missing" / "file.iso").empty());
    test::writeFile(tmp / "setup.exe", test::buildZip({{"CLIENT.EXE", test::toBytes("another"), {}}}));
    CHECK(lithtech::planImport("lithtech", tmp).empty());
    CHECK(lithtech::planImport("lithtech", tmp / "setup.exe").empty());
}

} // namespace

static const reluva::test::Suite kSuite("lithtech.unit.import", {
                                                                    {"install", testInstall},
                                                                    {"installer", testInstaller},
                                                                    {"image", testImage},
                                                                    {"incomplete", testIncomplete},
                                                                    {"damaged", testDamaged},
                                                                    {"nothing", testNothing},
                                                                });
