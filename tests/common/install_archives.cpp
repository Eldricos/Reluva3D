// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Installers and disc images opened as archives (openInstallArchive),
// each kind found by itself, and an import plan taking files from them.
//
//   reluva-tests common.unit.install_archives

#include "common/detection.h"
#include "common/install_archive.h"
#include "tests/support/installshield_writer.h"
#include "tests/support/iso_writer.h"
#include "tests/support/setup_factory_writer.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;
using Bytes = std::vector<uint8_t>;

Bytes bytesOf(const std::string &s) {
    return {s.begin(), s.end()};
}

Bytes readHost(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// A file whose pieces differ, larger than one piece a disc is copied in.
Bytes bigFile() {
    Bytes out(1500000);
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = uint8_t(i * 7 + i / 4096);
    return out;
}

std::unique_ptr<InstallArchive> open(const stdfs::path &path) {
    std::unique_ptr<InstallArchive> out;
    CHECK(!openInstallArchive(path, out));
    return out;
}

std::string copied(const InstallArchive &archive, const std::string &name) {
    std::ostringstream out;
    CHECK(!archive.copyTo(name, out));
    return out.str();
}

void testFolderAndZip(const stdfs::path &tmp) {
    test::writeFile(tmp / "game" / "Data" / "Level.dat", bytesOf("level"));
    test::writeFile(tmp / "game" / "setup.exe", bytesOf("MZ"));
    auto folder = open(tmp / "game");
    CHECK(folder && std::string(folder->kind()) == "folder" && folder->list().size() == 2);
    CHECK(folder && folder->has("DATA\\LEVEL.DAT") && folder->size("data/level.dat") == 5u);
    CHECK(folder && copied(*folder, "Data/Level.dat") == "level");

    test::writeFile(tmp / "pak.zip", test::buildZip({{"maps/one.bsp", bytesOf("one"), {}}}));
    auto zip = open(tmp / "pak.zip");
    CHECK(zip && std::string(zip->kind()) == "zip" && zip->list() == std::vector<std::string>{"maps/one.bsp"});
    CHECK(zip && copied(*zip, "MAPS/ONE.BSP") == "one" && !zip->size("maps/two.bsp"));
}

void testDisc(const stdfs::path &tmp) {
    const Bytes big = bigFile();
    test::writeFile(tmp / "game.iso",
                    test::makeIsoImage({{"MOVIES/INTRO.AVI", big}, {"README.TXT", bytesOf("hi")}}, "GAME"));
    auto disc = open(tmp / "game.iso");
    CHECK(disc && std::string(disc->kind()) == "disc" && disc->size("movies/intro.avi") == big.size());
    if (!disc)
        return;
    // In pieces, each told as it's written.
    std::ostringstream out;
    int told = 0;
    CHECK(!disc->copyTo("Movies/Intro.avi", out, [&](uint64_t) { return ++told, true; }));
    CHECK(out.str() == std::string(big.begin(), big.end()) && told == 2);
    std::ostringstream stopped;
    CHECK(disc->copyTo("movies/intro.avi", stopped, [](uint64_t) { return false; }));
    Bytes whole;
    CHECK(!disc->read("readme.txt", whole) && whole == bytesOf("hi"));
}

void testInstallers(const stdfs::path &tmp) {
    test::writeCabinet({tmp / "cd"}, {{"Data", "Map.dat", bytesOf("map data"), true, 1, -1, false}}, {{"Game", 0, 0}});
    auto cabinet = open(tmp / "cd" / "data1.hdr");
    CHECK(cabinet && std::string(cabinet->kind()) == "installshield" && cabinet->has("data/map.dat"));
    CHECK(cabinet && copied(*cabinet, "Data/Map.dat") == "map data");

    test::writeFile(tmp / "setup.exe", test::makeSetupFactory({{"\\Data", "Intro.k", {1, 2, 3}}}));
    auto setup = open(tmp / "setup.exe");
    CHECK(setup && std::string(setup->kind()) == "setup-factory" && setup->size("data/intro.k") == 3u);

    // COMPRESS.EXE's SZDD, all literals: the name's last letter kept in the file.
    Bytes szdd = {'S', 'Z', 'D', 'D', 0x88, 0xf0, 0x27, 0x33, 'A', 't', 5, 0, 0, 0, 0xff, 'h', 'e', 'l', 'l', 'o'};
    test::writeFile(tmp / "readme.tx_", szdd);
    auto compressed = open(tmp / "readme.tx_");
    CHECK(compressed && std::string(compressed->kind()) == "compress" &&
          compressed->list() == std::vector<std::string>{"readme.txt"});
    CHECK(compressed && copied(*compressed, "readme.txt") == "hello");

    // A program, but no installer; and no file at all.
    test::writeFile(tmp / "game.exe", bytesOf("MZ plain program"));
    std::unique_ptr<InstallArchive> none;
    CHECK(openInstallArchive(tmp / "game.exe", none) && !none);
    CHECK(openInstallArchive(tmp / "missing.zip", none) && !none);
}

void testImportFromArchives(const stdfs::path &tmp) {
    const Bytes big = bigFile();
    test::writeFile(tmp / "cd.iso", test::makeIsoImage({{"DATA/BIG.DAT", big}}, "CD"));
    test::writeFile(tmp / "patch.zip", test::buildZip({{"Fixed.dll", bytesOf("fixed"), {}}}));
    std::shared_ptr<const InstallArchive> disc = open(tmp / "cd.iso");
    std::shared_ptr<const InstallArchive> zip = open(tmp / "patch.zip");
    if (!disc || !zip)
        return;
    ImportPlan plan;
    CHECK(plan.add(disc, "data/big.dat", "Data/Big.dat") && plan.add(zip, "fixed.dll", "Fixed.dll"));
    CHECK(!plan.add(zip, "nothing.dll", "nothing.dll") && plan.files.size() == 2);
    CHECK(plan.totalBytes() == big.size() + 5);
    uint64_t last = 0;
    bool ordered = true;
    CHECK(!runImport(plan, tmp / "out", [&](uint64_t done, uint64_t total) {
        ordered = ordered && done >= last && done <= total;
        last = done;
        return true;
    }));
    CHECK(ordered && last == plan.totalBytes());
    CHECK(readHost(tmp / "out" / "Data" / "Big.dat") == big && readHost(tmp / "out" / "Fixed.dll") == bytesOf("fixed"));
    // Cancelled partway: nothing left behind.
    CHECK(runImport(plan, tmp / "stopped", [](uint64_t done, uint64_t) { return done < 100000; }));
    std::error_code e;
    CHECK(!stdfs::exists(tmp / "stopped" / "Data" / "Big.dat", e));
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.install_archives",
           {
               {"folder and zip", [](const stdfs::path &tmp) { testFolderAndZip(tmp); }},
               {"disc", [](const stdfs::path &tmp) { testDisc(tmp); }},
               {"installers", [](const stdfs::path &tmp) { testInstallers(tmp); }},
               {"import from archives", [](const stdfs::path &tmp) { testImportFromArchives(tmp); }},
           });
