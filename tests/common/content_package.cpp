// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_package.h"

#include "common/content_layout.h"

#include "tests/support/content_fixture.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::test;

namespace {

std::filesystem::path package(const std::filesystem::path &path, const std::vector<ZipFile> &files) {
    std::filesystem::create_directories(path.parent_path());
    const auto bytes = buildZip(files);
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return path;
}

ZipFile file(const std::string &name, const std::string &text) {
    return {name, toBytes(text), {}};
}

std::string text(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// What `store` holds, its folders' names sorted; staging folders included.
std::vector<std::string> folders(const std::filesystem::path &store) {
    std::vector<std::string> out;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(store, ec), end; !ec && it != end; it.increment(ec))
        out.push_back(it->path().filename().string());
    std::sort(out.begin(), out.end());
    return out;
}

void testUnpack(const std::filesystem::path &tmp) {
    const auto store = tmp / "store";
    const auto pack =
        package(tmp / "in" / "Big Pack.zip", {file("Pack/readme.txt", "read me"), file("Pack/maps/x.map", "map"),
                                              file("pack/Sounds\\boom.wav", "boom")});
    ContentPackageInfo info;
    CHECK(succeeded(inspectContentPackage(pack, {}, info)));
    CHECK((info == ContentPackageInfo{
                       "Pack", "Pack", 3, 14, false, {"Pack/readme.txt", "Pack/maps/x.map", "pack/Sounds/boom.wav"}}));
    // Inspecting writes nothing.
    CHECK(!std::filesystem::exists(store));

    std::filesystem::path folder;
    CHECK(succeeded(importContentPackage(store, pack, {}, folder)));
    CHECK(folder == store / "pack");
    CHECK(text(folder / "readme.txt") == "read me" && text(folder / "maps" / "x.map") == "map" &&
          text(folder / "Sounds" / "boom.wav") == "boom");
    CHECK(text(folder / "reluva.mod.ini") == "[mod]\nschema=1\nname=Pack\n");
    CHECK((folders(store) == std::vector<std::string>{"pack"}));

    // The same package again: the folder it made before.
    std::filesystem::path again;
    CHECK(succeeded(importContentPackage(store, pack, {}, again)) && again == folder);
    CHECK((folders(store) == std::vector<std::string>{"pack"}));
    // Another with the same name but other bytes: a folder of its own.
    const auto other =
        package(tmp / "in" / "other.zip", {file("Pack/readme.txt", "read me"), file("Pack/maps/x.map", "MAP"),
                                           file("pack/Sounds\\boom.wav", "boom")});
    std::filesystem::path second;
    CHECK(succeeded(importContentPackage(store, other, {}, second)) && second == store / "pack-2");
    CHECK(text(second / "maps" / "x.map") == "MAP");
    // One with an extra file isn't the first either.
    const auto more =
        package(tmp / "in" / "more.zip", {file("Pack/readme.txt", "read me"), file("Pack/maps/x.map", "map"),
                                          file("pack/Sounds\\boom.wav", "boom"), file("Pack/new", "")});
    std::filesystem::path third;
    CHECK(succeeded(importContentPackage(store, more, {}, third)) && third == store / "pack-3");

    // Without a wrapping folder, the package's own name.
    const auto loose = package(tmp / "in" / "Loose Files!.zip", {file("a.txt", "a"), file("dir/b.txt", "b")});
    CHECK(succeeded(inspectContentPackage(loose, {}, info)));
    CHECK((info == ContentPackageInfo{"Loose Files!", "", 2, 2, false, {"a.txt", "dir/b.txt"}}));
    std::filesystem::path plain;
    CHECK(succeeded(importContentPackage(store, loose, {}, plain)) && plain == store / "loose-files-");
    CHECK(text(plain / "a.txt") == "a" && text(plain / "reluva.mod.ini") == "[mod]\nschema=1\nname=Loose Files!\n");
    // Two top folders aren't a wrapping.
    const auto two = package(tmp / "in" / "two.zip", {file("one/a", "a"), file("two/b", "b")});
    CHECK(succeeded(inspectContentPackage(two, {}, info)) && info.wrapper.empty() && info.name == "two");
}

void testOwnManifest(const std::filesystem::path &tmp) {
    const auto store = tmp / "store";
    const std::string manifest = "[mod]\nschema=1\nid=own\nname=Own Mod\nversion=2\n";
    const auto pack =
        package(tmp / "in" / "own.zip", {file("Own/reluva.mod.ini", manifest), file("Own/data/reluva.mod.ini", "x")});
    ContentPackageInfo info;
    CHECK(succeeded(inspectContentPackage(pack, {}, info)) && info.manifest && info.name == "Own");
    std::filesystem::path folder;
    CHECK(succeeded(importContentPackage(store, pack, {}, folder)));
    // Its own, as it was; a deeper one is only a file.
    CHECK(text(folder / "reluva.mod.ini") == manifest && text(folder / "data" / "reluva.mod.ini") == "x");

    // One the library couldn't read is refused, and nothing is left.
    const auto bad = package(tmp / "in" / "bad.zip", {file("reluva.mod.ini", "[mod]\nschema=99\n")});
    CHECK(succeeded(inspectContentPackage(bad, {}, info)) && info.manifest);
    std::filesystem::path kept = folder;
    CHECK(importContentPackage(store, bad, {}, kept) && kept == folder);
    CHECK((folders(store) == std::vector<std::string>{"own"}));
    // A name Reluva can't write on one line in its manifest is refused.
    std::filesystem::create_directories(tmp / "in");
    const auto oneLine = package(tmp / "in" / "a\nb.zip", {file("x", "x")});
    CHECK(importContentPackage(store, oneLine, {}, kept) && kept == folder);
}

void testPathRules(const std::filesystem::path &tmp) {
    const auto store = tmp / "store";
    const std::vector<std::vector<ZipFile>> refused = {
        {file("../evil", "x")},
        {file("/abs", "x")},
        {file("C:/x", "x")},
        {file("a/../b", "x")},
        {file("a\\..\\b", "x")},
        {file("./a", "x")},
        {file("con.txt", "x")},
        {file("dir/Aux", "x")},
        {file("x.", "x")},
        {file("x ", "x")},
        {file("a?b", "x")},
        {file("a\x01", "x")},
        {file("a//b", "x")},
        {file(".rms-stage-0/y", "x")},
        {file("d/.RMS-STAGE-x", "x")},
        {file("Same", "x"), file("same", "y")},
        {file("Dir/a", "x"), file("dir\\A", "y")},
        {file("a", "x"), file("A/b", "y")},
        {},
    };
    int n = 0;
    for (const auto &files : refused) {
        const auto pack = package(tmp / "in" / ("p" + std::to_string(n++) + ".zip"), files);
        ContentPackageInfo info{"kept", "", 0, 0, false};
        std::filesystem::path folder = "kept";
        if (!inspectContentPackage(pack, {}, info) || !importContentPackage(store, pack, {}, folder)) {
            std::fprintf(stderr, "  accepted package %d\n", n - 1);
            CHECK(false);
        }
        CHECK(info.name == "kept" && folder == "kept");
    }
    CHECK(folders(store).empty());
    // Not a package at all.
    std::filesystem::path folder;
    const auto notZip = tmp / "in" / "not.zip";
    std::ofstream(notZip) << "not a zip";
    CHECK(importContentPackage(store, notZip, {}, folder) && folder.empty());
    CHECK(importContentPackage(store, tmp / "in" / "missing.zip", {}, folder) && folder.empty());
    CHECK(folders(store).empty());
}

void testLimits(const std::filesystem::path &tmp) {
    const auto store = tmp / "store";
    const auto pack = package(tmp / "in" / "p.zip", {file("a/b/c", "1234"), file("d", "56")});
    const ContentPackageLimits exact{2, 4, 6, 2};
    ContentPackageInfo info;
    CHECK(succeeded(inspectContentPackage(pack, exact, info)) && info.bytes == 6 && info.files == 2);
    auto check = [&](ContentPackageLimits limits) {
        CHECK(inspectContentPackage(pack, limits, info));
        std::filesystem::path folder;
        CHECK(importContentPackage(store, pack, limits, folder) && folder.empty());
    };
    auto fewer = exact;
    fewer.files = 1;
    check(fewer);
    auto smaller = exact;
    smaller.fileBytes = 3;
    check(smaller);
    auto less = exact;
    less.totalBytes = 5;
    check(less);
    auto shallower = exact;
    shallower.depth = 1;
    check(shallower);
    CHECK(folders(store).empty());
    std::filesystem::path folder;
    CHECK(succeeded(importContentPackage(store, pack, exact, folder)) && text(folder / "a" / "b" / "c") == "1234");
}

void testDamaged(const std::filesystem::path &tmp) {
    const auto store = tmp / "store";
    auto bytes = buildZip({file("good", "good"), file("bad", "bad!")});
    // The second file's bytes, after its local header and name.
    const auto at = std::search(bytes.begin(), bytes.end(), std::begin("bad!"), std::end("bad!") - 1);
    CHECK(at != bytes.end());
    if (at != bytes.end())
        *at = 'B';
    const auto pack = tmp / "damaged.zip";
    std::ofstream(pack, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    // Its directory is sound, so only unpacking finds it.
    ContentPackageInfo info;
    CHECK(succeeded(inspectContentPackage(pack, {}, info)));
    std::filesystem::path folder;
    CHECK(importContentPackage(store, pack, {}, folder) && folder.empty());
    CHECK(folders(store).empty());
}

void testPlacement(const std::filesystem::path &tmp) {
    const auto store = tmp / "store";
    const auto pack =
        package(tmp / "in" / "Cars.zip", {file("Cars/viper/car.viv", "viper"), file("Cars/viper/readme.txt", "about"),
                                          file("Cars/other/car.viv", "other"), file("Cars/readme.txt", "read me")});
    ContentPackageInfo info;
    CHECK(succeeded(inspectContentPackage(pack, {}, info)));
    ContentLayout layout;
    layout.game = "Racer";
    layout.folders = {"GameData"};
    layout.slots.push_back({"car", "GameData/CarModel", "car.viv", {"Amd7"}, {}, true});
    const auto check = checkContentLayout(layout, info.names);
    std::map<std::string, std::string> placed;
    CHECK(succeeded(placeContentPackage(layout, check, {{false, ""}, {true, "amd7"}}, placed)));
    std::filesystem::path folder;
    CHECK(succeeded(importContentPackage(store, pack, {}, folder, &placed)));
    CHECK(folder == store / "cars");
    CHECK(text(folder / "GameData" / "CarModel" / "Amd7" / "car.viv") == "viper" &&
          text(folder / "GameData" / "CarModel" / "Amd7" / "readme.txt") == "about" &&
          text(folder / "Readme" / "Cars" / "readme.txt") == "read me" &&
          text(folder / "reluva.mod.ini") == "[mod]\nschema=1\nname=Cars\n");
    CHECK(!std::filesystem::exists(folder / "other") && !std::filesystem::exists(folder / "viper") &&
          !std::filesystem::exists(folder / "GameData" / "CarModel" / "other"));

    // A placement is checked as the package's names are, and must be this package's.
    const auto refused = [&](const std::map<std::string, std::string> &placement, const std::string &message) {
        std::filesystem::path none;
        const Error e = importContentPackage(store, pack, {}, none, &placement);
        CHECK(e && e.message == message && none.empty());
    };
    refused({{"Cars/viper/car.viv", "a"}, {"elsewhere", "b"}}, "Cars.zip isn't the package its files were placed for");
    refused({}, "Cars.zip: none of its files was placed");
    refused({{"Cars/viper/car.viv", "../a"}}, "Cars.zip has a file that can't be unpacked safely: Cars/viper/car.viv");
    refused({{"Cars/viper/car.viv", "a/b/c"}, {"Cars/other/car.viv", "a/b/c/d"}},
            "Cars.zip has a/b/c as both a file and a folder");
    refused({{"Cars/viper/car.viv", "x/A"}, {"Cars/other/car.viv", "X/a"}},
            "Cars.zip has two files named X/a, ignoring case");
    refused({{"Cars/viper/car.viv", ".rms-stage-x/a"}},
            "Cars.zip has a file that can't be unpacked safely: Cars/viper/car.viv");
    ContentPackageLimits shallow;
    shallow.depth = 1;
    std::map<std::string, std::string> deep{{"Cars/viper/car.viv", "a/b/c"}};
    std::filesystem::path none;
    const Error e = importContentPackage(store, pack, shallow, none, &deep);
    CHECK(e && e.message == "Cars.zip: Cars/viper/car.viv is in too many folders");
    CHECK((folders(store) == std::vector<std::string>{"cars"}));

    // A manifest of its own in the folder it's laid out from is the mod's, not one made for it.
    const std::string manifest = "[mod]\nschema=1\nname=Shiny\nversion=2\n";
    const auto shiny = package(tmp / "in" / "Shiny.zip",
                               {file("Shiny/game/shiny.pak", "pak"), file("Shiny/game/reluva.mod.ini", manifest),
                                file("Shiny/readme.txt", "read me")});
    ContentLayout paks;
    paks.game = "Paks";
    paks.files = {"*.pak"};
    ContentPackageInfo shinyInfo;
    CHECK(succeeded(inspectContentPackage(shiny, {}, shinyInfo)));
    std::map<std::string, std::string> laid;
    CHECK(succeeded(placeContentPackage(paks, checkContentLayout(paks, shinyInfo.names), {}, laid)));
    CHECK(succeeded(importContentPackage(tmp / "store2", shiny, {}, folder, &laid)));
    CHECK(text(folder / "shiny.pak") == "pak" && text(folder / "reluva.mod.ini") == manifest);
}

void testManager(const std::filesystem::path &tmp) {
    std::vector<std::string> warnings;
    ContentFixture fixture(tmp);
    const auto pack = package(tmp / "in" / "pack.zip", {file("Pack/asset", "packed")});
    std::string id;
    CHECK(succeeded(fixture.manager.importPackage(pack, id, warnings)) && !id.empty());
    const auto *mod = fixture.manager.findMod(id);
    CHECK(mod && mod->metadataUsable && mod->observed.name == "Pack" &&
          std::filesystem::equivalent(mod->record.folder, fixture.manager.packageStore() / "pack"));
    // Registered, not enabled.
    const auto *profile = fixture.manager.findProfile(fixture.profile);
    CHECK(profile && std::find(profile->choices.enabledMods.begin(), profile->choices.enabledMods.end(), id) ==
                         profile->choices.enabledMods.end());
    // Again: the same mod.
    std::string again;
    CHECK(succeeded(fixture.manager.importPackage(pack, again, warnings)) && again == id);
    // A package refused registers nothing.
    const auto bad = package(tmp / "in" / "bad.zip", {file("../x", "x")});
    std::string none;
    CHECK(fixture.manager.importPackage(bad, none, warnings) && none.empty());
    // Placed where the game's layout says.
    const auto car = package(tmp / "in" / "car.zip", {file("viper/car.viv", "car")});
    const std::map<std::string, std::string> placed{{"viper/car.viv", "GameData/CarModel/Viper/car.viv"}};
    std::string placedId;
    CHECK(succeeded(fixture.manager.importPackage(car, placedId, warnings, {}, &placed)));
    const auto *carMod = fixture.manager.findMod(placedId);
    CHECK(carMod && text(carMod->record.folder / "GameData" / "CarModel" / "Viper" / "car.viv") == "car" &&
          !std::filesystem::exists(carMod->record.folder / "viper"));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_package", {
                                                                           {"unpack", testUnpack},
                                                                           {"own manifest", testOwnManifest},
                                                                           {"path rules", testPathRules},
                                                                           {"limits", testLimits},
                                                                           {"damaged", testDamaged},
                                                                           {"placement", testPlacement},
                                                                           {"manager", testManager},
                                                                       });
