// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_package.h"

#include "tests/support/content_fixture.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <fstream>
#include <iterator>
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
    CHECK((info == ContentPackageInfo{"Pack", "Pack", 3, 14, false}));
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
    CHECK((info == ContentPackageInfo{"Loose Files!", "", 2, 2, false}));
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
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_package", {
                                                                           {"unpack", testUnpack},
                                                                           {"own manifest", testOwnManifest},
                                                                           {"path rules", testPathRules},
                                                                           {"limits", testLimits},
                                                                           {"damaged", testDamaged},
                                                                           {"manager", testManager},
                                                                       });
