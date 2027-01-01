// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_archive.h"
#include "common/content_layout.h"
#include "common/content_package.h"
#include "common/ea_car_installer.h"

#include "tests/support/content_fixture.h"
#include "tests/support/program_writer.h"

#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::test;

namespace {

using Files = std::vector<std::pair<std::string, std::string>>;

void add32(std::vector<uint8_t> &out, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

// An installer as EA's are laid out (docs/common/ea-car-installer.md):
// its program, its table at 0xf600, its files end to end.
std::vector<uint8_t> installer(const Files &files, uint32_t kind = 1, uint32_t serial = 25,
                               uint32_t end = kEaCarTable) {
    std::vector<uint8_t> out = program(end);
    add32(out, kind);
    add32(out, serial);
    add32(out, static_cast<uint32_t>(files.size()));
    for (const auto &[name, bytes] : files) {
        add32(out, static_cast<uint32_t>(bytes.size()));
        std::string padded = name;
        padded.resize(12, '\0');
        out.insert(out.end(), padded.begin(), padded.end());
    }
    for (const auto &[name, bytes] : files)
        out.insert(out.end(), bytes.begin(), bytes.end());
    return out;
}

const Files kCar{{"car.viv", "BIGF a car's archive"}, {"CAR3D.BNK", "its sounds"}, {"ocar3D.bnk", "others'"}};

std::filesystem::path put(const std::filesystem::path &path, const std::vector<uint8_t> &bytes) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return path;
}

std::string readText(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

void testFound(const std::filesystem::path &tmp) {
    using Kind = ContentArchiveKind;
    CHECK(
        (findContentArchive(put(tmp / "car.exe", installer(kCar))) == Kind{ContentArchiveFormat::kEaCar, kEaCarTable}));
    // The table is where the program reads it, or it isn't one.
    CHECK(findContentArchive(put(tmp / "moved.exe", installer(kCar, 1, 25, 0x8000))).format ==
          ContentArchiveFormat::kProgram);
    // Its sizes come to the file's end, exactly.
    std::vector<uint8_t> longer = installer(kCar);
    longer.push_back(0);
    CHECK(findContentArchive(put(tmp / "longer.exe", longer)).format == ContentArchiveFormat::kProgram);
    std::vector<uint8_t> shorter = installer(kCar);
    shorter.pop_back();
    CHECK(findContentArchive(put(tmp / "shorter.exe", shorter)).format == ContentArchiveFormat::kProgram);
    CHECK(findContentArchive(put(tmp / "none.exe", installer({}))).format == ContentArchiveFormat::kProgram);
}

void testRead(const std::filesystem::path &tmp) {
    EaCarInstaller car;
    CHECK(succeeded(car.open(put(tmp / "car.exe", installer(kCar)), 16, 1 << 20, 1 << 20)));
    CHECK(car.serial() == 25);
    CHECK(car.files().size() == 3);
    std::vector<std::string> names;
    std::vector<std::string> bytes;
    CHECK(succeeded(car.read([&](size_t i, std::vector<uint8_t> &data) {
        names.push_back(car.files()[i].name);
        bytes.emplace_back(data.begin(), data.end());
        return Error::success();
    })));
    CHECK((names == std::vector<std::string>{"car.viv", "CAR3D.BNK", "ocar3D.bnk"}));
    CHECK((bytes == std::vector<std::string>{kCar[0].second, kCar[1].second, kCar[2].second}));
    // A name of all twelve letters, which the program ends itself.
    EaCarInstaller twelve;
    CHECK(succeeded(twelve.open(put(tmp / "twelve.exe", installer({{"abcdefgh.viv", "x"}})), 16, 64, 64)));
    CHECK(twelve.files()[0].name == "abcdefgh.viv");
}

void testRefused(const std::filesystem::path &tmp) {
    EaCarInstaller car;
    CHECK(car.open(put(tmp / "show.exe", installer(kCar, 0)), 16, 1 << 20, 1 << 20).message ==
          "show.exe adds a showcase to a car already installed, which Reluva can't place");
    // Out of the car's folder: not a table the program could have been given.
    for (const char *name : {"..\\car.viv", "a/car.viv", "..", "c:car.viv"})
        CHECK(findContentArchive(put(tmp / "out.exe", installer({{name, "x"}}))).format ==
              ContentArchiveFormat::kProgram);
    CHECK(car.open(put(tmp / "many.exe", installer(kCar)), 2, 1 << 20, 1 << 20).message ==
          "many.exe has more than 2 files");
    CHECK(car.open(tmp / "many.exe", 16, 8, 1 << 20).message == "many.exe: car.viv is too large to unpack");
    CHECK(car.open(tmp / "many.exe", 16, 64, 30).message == "many.exe is too large to unpack");
    CHECK(car.open(put(tmp / "plain.exe", program(kEaCarTable)), 16, 64, 64).message ==
          "Can't read plain.exe as an EA car installer");
}

void testChanged(const std::filesystem::path &tmp) {
    const auto file = put(tmp / "car.exe", installer(kCar));
    EaCarInstaller car;
    CHECK(succeeded(car.open(file, 16, 1 << 20, 1 << 20)));
    Files other = kCar;
    other[1].second = "its Sounds";
    put(file, installer(other));
    CHECK(car.read([](size_t, std::vector<uint8_t> &) { return Error::success(); }).message ==
          "car.exe has changed since it was checked");
}

void testPackage(const std::filesystem::path &tmp) {
    const auto file = put(tmp / "456g_e.exe", installer(kCar));
    ContentPackageInfo info;
    CHECK(succeeded(inspectContentPackage(file, {}, info)));
    CHECK((info.names == std::vector<std::string>{"car.viv", "CAR3D.BNK", "ocar3D.bnk"}));
    // Laid out as Need for Speed III's cars are: a new one, named by the player.
    ContentLayout layout;
    layout.game = "Need for Speed III";
    layout.folders = {"GameData", "FeData"};
    layout.slots.push_back({"car", "GameData/CarModel", "car.viv", {"f355"}, {"Traffic"}, true});
    const ContentLayoutCheck check = checkContentLayout(layout, info.names);
    CHECK(check.verdict == ContentLayoutVerdict::kChoose);
    std::map<std::string, std::string> placed;
    CHECK(succeeded(placeContentPackage(layout, check, {{true, "456g"}}, placed)));
    std::filesystem::path folder;
    CHECK(succeeded(importContentPackage(tmp / "store", file, {}, folder, &placed)));
    CHECK(readText(folder / "GameData" / "CarModel" / "456g" / "car.viv") == kCar[0].second);
    CHECK(readText(folder / "GameData" / "CarModel" / "456g" / "ocar3D.bnk") == kCar[2].second);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.ea_car_installer", {
                                                                            {"found", testFound},
                                                                            {"read", testRead},
                                                                            {"refused", testRefused},
                                                                            {"changed", testChanged},
                                                                            {"package", testPackage},
                                                                        });
