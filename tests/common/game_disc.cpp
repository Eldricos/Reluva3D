// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A game's CD as a folder or as its image (common/game_disc.h), and an
// InstallShield cabinet's volumes over both, all made here.

#include "common/detection.h"
#include "common/game_disc.h"
#include "common/installshield.h"

#include "tests/support/installshield_writer.h"
#include "tests/support/iso_writer.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace reluva;
namespace fs = std::filesystem;

namespace {

std::vector<uint8_t> readAll(const fs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The same file is found and read the same way in a folder, an .iso and a
// cue sheet's raw track.
void testRead(const fs::path &tmp) {
    std::vector<uint8_t> data(5000);
    for (size_t i = 0; i < data.size(); ++i)
        data[i] = uint8_t(i * 3 + i / 256);
    test::writeFile(tmp / "cd/Data/Big.bin", data);
    const auto entries = test::isoEntriesIn(tmp / "cd");
    test::writeFile(tmp / "one.iso", test::makeIsoImage(entries, "ONE"));
    test::writeFile(tmp / "two.bin", test::makeIsoImage(entries, "TWO", true));
    test::writeFile(tmp / "two.cue",
                    test::toBytes("FILE \"two.bin\" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n"));
    for (const char *source : {"cd", "one.iso", "two.cue"}) {
        const std::vector<GameDisc> discs = gameDiscsIn(tmp / source);
        CHECK(!discs.empty());
        if (discs.empty())
            continue;
        const auto file = discs.front().find("DATA/big.BIN");
        CHECK(file && file->size == data.size() && file->track.has_value() == (std::string(source) != "cd"));
        if (!file)
            continue;
        std::vector<uint8_t> out(3000);
        CHECK(!file->read(1500, out.data(), out.size()) &&
              std::equal(out.begin(), out.end(), data.begin() + std::ptrdiff_t(1500)));
        CHECK(file->read(2001, out.data(), out.size())); // one byte more than it has
        CHECK(file->read(UINT64_MAX, out.data(), 2));
        CHECK(!discs.front().find("Data") && !discs.front().find("Data/none.bin"));

        ImportPlan plan;
        plan.files.emplace_back(*file, "big.bin");
        const fs::path dest = tmp / (std::string(source) + "-out");
        CHECK(!runImport(plan, dest, nullptr) && readAll(dest / "big.bin") == data);
    }
}

// CDs side by side, in folders and in images, are all found; an image
// given by itself is alone, and a file that isn't one gives its folder.
void testSideBySide(const fs::path &tmp) {
    test::writeFile(tmp / "top.txt", {1});
    test::writeFile(tmp / "b/two.txt", {2});
    test::writeFile(tmp / "a/one.txt", {3});
    test::writeFile(tmp / "c.iso", test::makeIsoImage({{"THREE.TXT", {4}}}, "C"));
    test::writeFile(tmp / "d.iso", test::toBytes("not an image"));
    const auto holds = [&](const fs::path &source, const std::vector<std::string> &wanted) {
        const std::vector<GameDisc> discs = gameDiscsIn(source);
        bool all = discs.size() == wanted.size();
        for (size_t i = 0; all && i < discs.size(); ++i)
            all = discs[i].find(wanted[i]).has_value();
        return all;
    };
    CHECK(holds(tmp, {"top.txt", "one.txt", "two.txt", "three.txt"}));
    CHECK(holds(tmp / "top.txt", {"top.txt", "one.txt", "two.txt", "three.txt"}));
    CHECK(holds(tmp / "c.iso", {"three.txt"}));
    CHECK(holds(tmp / "d.iso", {"top.txt", "one.txt", "two.txt", "three.txt"}));
    CHECK(gameDiscsIn(tmp / "gone/away").empty());
}

// InstallShield 6's cabinet over three CDs: the first and last as images,
// the second a folder with a file of its own beside its volume.
void testCabinetInImages(const fs::path &tmp) {
    std::vector<test::CabinetFile> files(4);
    files[0] = {"", "game.exe", test::toBytes("the program")};
    files[1] = {"Dat", "voice.pak", test::toBytes("the voices")};
    files[1].volume = 2;
    files[1].loose = true;
    files[2] = {"Dat", "movie.pak", std::vector<uint8_t>(0x8000 + 77, 5), true, 2, -1, true};
    files[3] = {"Dat", "last.pak", test::toBytes("the last"), true, 3};
    test::writeCabinet({tmp / "cd1", tmp / "cd2", tmp / "cd3"}, files, {{"Game", 0, 3}}, 0x0100600c);
    for (const char *cd : {"cd1", "cd3"})
        test::writeFile(tmp / (std::string(cd) + ".iso"), test::makeIsoImage(test::isoEntriesIn(tmp / cd), cd));

    InstallShieldCabinet cab;
    const auto first = gameDiscsIn(tmp / "cd1.iso");
    CHECK(first.size() == 1 && !readInstallShieldCabinet(first.at(0), "data1.hdr", cab));
    CHECK(cab.name == "data1.hdr" && cab.header.path == tmp / "cd1.iso" && cab.files.size() == 4);
    if (cab.files.size() != 4)
        return;
    CHECK(cab.reachable(0) && !cab.reachable(1) && !cab.reachable(2) && !cab.reachable(3));
    CHECK(cab.files[1].loose && cab.files[1].volume == 2 && !cab.files[0].loose && !cab.files[2].loose);
    CHECK(findInstallShieldVolumes(cab, GameDisc(tmp / "cd2")) == 1);
    CHECK(findInstallShieldVolumes(cab, gameDiscsIn(tmp / "cd3.iso").at(0)) == 1);
    std::vector<uint8_t> out;
    for (const size_t i : {size_t(0), size_t(2), size_t(3)})
        CHECK(cab.reachable(i) && !extractInstallShieldFile(cab, i, out) && out == files[i].data);
    // The loose one is the CD's to give, not a volume's.
    CHECK(!cab.reachable(1));
    const Error loose = extractInstallShieldFile(cab, 1, out);
    CHECK(loose && loose.message.find("voice.pak") != std::string::npos);
    CHECK(GameDisc(tmp / "cd2").find("voice.pak")->size == cab.files[1].size);

    // Another version's header isn't guessed at.
    test::writeCabinet({tmp / "v5"}, {files[0]}, {{"Game", 0, 0}}, 0x01005000);
    CHECK(readInstallShieldCabinet(GameDisc(tmp / "v5"), "data1.hdr", cab));
    CHECK(readInstallShieldCabinet(GameDisc(tmp), "data1.hdr", cab)); // none there
}

} // namespace

static const test::Suite kSuite("common.unit.game_disc", {
                                                             {"read alike", testRead},
                                                             {"side by side", testSideBySide},
                                                             {"a cabinet in images", testCabinetInImages},
                                                         });
