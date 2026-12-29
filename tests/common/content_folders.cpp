// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Mods read as folders over a release of several folders (P7.4), as a
// hosted program's drives show them: the layers, the patches to its
// programs, and its mods' scripts.

#include "common/content_folders.h"
#include "common/mod_directory_archive.h"
#include "common/sha256.h"

#include "tests/support/content_fixture.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <set>

using namespace reluva;
using namespace reluva::test;

namespace {

namespace stdfs = std::filesystem;

std::string sha256(const std::string &bytes) {
    Sha256 hash;
    hash.update(bytes.data(), bytes.size());
    return hash.hexDigest();
}

// The session keeps a folder as the system spells it (on Windows, not
// always as the test did).
bool same(const stdfs::path &a, const stdfs::path &b) {
    std::error_code ec;
    return stdfs::equivalent(a, b, ec);
}

std::string read(const ContentScriptFiles &files, const std::string &name) {
    std::optional<std::vector<uint8_t>> bytes;
    if (files.read(name, 1024, bytes) || !bytes)
        return "(missing)";
    return {bytes->begin(), bytes->end()};
}

// The fixture's game, with its CD beside it: a second release folder.
struct FolderFixture : ContentFixture {
    stdfs::path cd;
    explicit FolderFixture(const stdfs::path &tmp) : ContentFixture(tmp, "nfs", "nfs3", "NFS III"), cd(tmp / "cd") {
        writeFile(cd / "asset", "cd");
        writeFile(cd / "Tracks" / "cd-only.trk", "cd");
    }
    ContentRelease release() const { return {game, stdfs::path(), cd}; }
};

void testLayers(const stdfs::path &tmp) {
    FolderFixture fixture(tmp);
    // A choice of the release's file met by the CD alone, and one by what
    // the callback says a folder has.
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "tracks/cd-only.trk", "")));
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "packed.txt", "")));
    writeFile(fixture.mods / "beta" / "Tracks" / "cd-only.trk", "beta");
    writeFile(fixture.mods / "beta" / "packed.txt", "beta");
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    std::vector<stdfs::path> asked;
    const ContentFolderSupplies supplies = [&](const stdfs::path &folder, std::string_view name) {
        asked.push_back(folder);
        return folder == fixture.game && name == "packed.txt";
    };
    std::vector<ContentFolderLayer> layers;
    std::vector<std::string> unmet;
    CHECK(succeeded(contentFolderLayers(*session, fixture.release(), "Some Game", supplies, layers, &unmet)));
    CHECK(unmet.empty());
    CHECK(layers.size() == 2 && same(layers[0].folder, fixture.mods / "alpha") &&
          same(layers[1].folder, fixture.mods / "beta"));
    // Every mod's copy is left out, so the release's shows.
    if (layers.size() == 2)
        CHECK(layers[0].hidden == layers[1].hidden &&
              (layers[1].hidden == std::set<std::string>{"packed.txt", "tracks/cd-only.trk"}));
    // The empty folder is never asked about.
    CHECK(std::find(asked.begin(), asked.end(), stdfs::path()) == asked.end());

    // Without the CD, or what the callback supplies, the choices go unmet.
    unmet.clear();
    CHECK(succeeded(contentFolderLayers(*session, {fixture.game}, "Some Game", nullptr, layers, &unmet)));
    CHECK(unmet.size() == 2);
    CHECK(layers.size() == 2 && !contentDeletionHides(layers[1].hidden, "packed.txt"));

    // The game's own kind of mod isn't a folder of files.
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    const auto native = fixture.start({true, true});
    CHECK(native != nullptr);
    if (!native)
        return;
    const Error refused = contentFolderLayers(*native, fixture.release(), "Some Game", nullptr, layers, &unmet);
    CHECK(refused &&
          refused.message == "Some Game can't play mod:" + fixture.campaign + ": only mods that add or replace files");
    CHECK(layers.size() == 2);
}

// An add-on kept as an official layer (P9.2) is a folder over the
// release, with a profile or without; one that hides files can't be.
void testOfficialLayers(const stdfs::path &tmp) {
    OfficialContent patch;
    patch.id = "patch";
    patch.folder = tmp / "patch";
    OfficialContent pack;
    pack.id = "pack";
    pack.kind = ContentKind::kOfficialExpansion;
    pack.folder = tmp / "pack";
    std::vector<ContentFolderLayer> layers;
    CHECK(succeeded(officialFolderLayers({patch, pack}, "Some Game", layers)));
    CHECK(layers.size() == 2 && layers[0].folder == patch.folder && layers[1].folder == pack.folder &&
          layers[0].hidden.empty());
    CHECK(succeeded(officialFolderLayers({}, "Some Game", layers)) && layers.empty());
    for (int i = 0; i < 2; ++i) {
        OfficialContent hiding = patch;
        if (i == 0)
            hiding.deletions = {"old.dat"};
        else
            hiding.renames = {{"old.dat", "new.dat"}};
        layers = {{tmp, {}}};
        const Error refused = officialFolderLayers({hiding}, "Some Game", layers);
        CHECK(refused && refused.message ==
                             "Some Game can't play the official layer patch: it removes or renames the game's files");
        CHECK(layers.size() == 1);
    }
}

void testPatches(const stdfs::path &tmp) {
    FolderFixture fixture(tmp);
    // One program on the CD alone; another on both, the install's read.
    writeFile(fixture.cd / "cd.exe", "cd program");
    writeFile(fixture.cd / "both.exe", "cd copy");
    writeFile(fixture.game / "Both.exe", "install copy");
    writeFile(fixture.cd / "data.bin", "not a program");
    writeFile(fixture.mods / "coded" / "reluva.mod.ini", "[mod]\nschema=1\nname=Coded\nversion=1\n");
    writeFile(fixture.mods / "coded" / "cd.exe.rpatch",
              "reluva-patch 1\nprogram " + sha256("cd program") + "\n0 00 01\n");
    writeFile(fixture.mods / "coded" / "both.exe.rpatch",
              "reluva-patch 1\nprogram " + sha256("install copy") + "\n0 00 01\n");
    writeFile(fixture.mods / "coded" / "data.bin.rpatch",
              "reluva-patch 1\nprogram " + sha256("not a program") + "\n0 00 01\n");
    // A library the game loads from below its top, named as at its own.
    writeFile(fixture.game / "Libs" / "drv.dll", "driver");
    writeFile(fixture.game / "Libs" / "both.exe", "below copy");
    writeFile(fixture.mods / "coded" / "drv.dll.rpatch", "reluva-patch 1\nprogram " + sha256("driver") + "\n0 00 01\n");
    // Below the top, a patch is an ordinary file, and a folder of the
    // name of the release's file is no collision.
    writeFile(fixture.mods / "coded" / "sub" / "cd.exe.rpatch", "x");
    writeFile(fixture.mods / "coded" / "data.bin" / "member.txt", "x");
    std::string coded;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "coded", coded)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, coded, true)));
    const auto session = fixture.start({true, false}, {"guest-code-modify"});
    CHECK(session != nullptr);
    if (!session)
        return;
    ContentCodeReview review;
    CHECK(succeeded(reviewFolderPatches(
        *session, fixture.release(), [](std::string_view name) { return name.ends_with(".exe"); }, review)));
    std::vector<std::string> named;
    for (const ContentCodeItem &item : review.items())
        named.push_back(item.name + " " + item.target + " " + item.targetDigest);
    std::sort(named.begin(), named.end());
    CHECK((named == std::vector<std::string>{"both.exe.rpatch both.exe " + sha256("install copy"),
                                             "cd.exe.rpatch cd.exe " + sha256("cd program")}));
    const auto program = [](std::string_view name) { return name.ends_with(".exe") || name.ends_with(".dll"); };
    // Without the folder below, the library isn't there to be checked against.
    ContentCodeReview top;
    CHECK(succeeded(reviewFolderPatches(*session, fixture.release(), program, top)));
    CHECK(top.items().size() == 2);
    CHECK(std::any_of(top.refused().begin(), top.refused().end(),
                      [](const std::string &why) { return why.find("drv.dll.rpatch") != std::string::npos; }));
    // With it, the library's patch is reviewed; the top's program keeps its name.
    std::vector<std::unique_ptr<Archive>> below;
    auto libs = std::make_unique<ModDirectoryArchive>();
    CHECK(succeeded(libs->open(fixture.game / "Libs")));
    below.push_back(std::move(libs));
    ContentCodeReview deeper;
    CHECK(succeeded(reviewFolderPatches(*session, fixture.release(), program, deeper, std::move(below))));
    named.clear();
    for (const ContentCodeItem &item : deeper.items())
        named.push_back(item.name + " " + item.target + " " + item.targetDigest);
    std::sort(named.begin(), named.end());
    CHECK((named == std::vector<std::string>{"both.exe.rpatch both.exe " + sha256("install copy"),
                                             "cd.exe.rpatch cd.exe " + sha256("cd program"),
                                             "drv.dll.rpatch drv.dll " + sha256("driver")}));
}

const std::string kScript = R"(-- reluva-script 1
-- level content
function build()
    reluva.write("made.txt", reluva.read("asset") .. " " .. reluva.read("tracks/cd-only.trk"))
    reluva.write("asset", "script")
    print("built")
end
)";

void testScripts(const stdfs::path &tmp) {
    FolderFixture fixture(tmp);
    writeFile(fixture.mods / "alpha" / "reluva.mod.ini", "[mod]\nschema=1\nname=Alpha\nversion=1\n");
    writeFile(fixture.mods / "alpha" / "reluva.mod.lua", kScript);
    writeFile(fixture.mods / "alpha" / "Tracks" / "hidden.trk", "alpha");
    writeFile(fixture.cd / "Tracks" / "hidden.trk", "cd");
    writeFile(fixture.cd / "Tracks" / "both.trk", "cd");
    writeFile(fixture.game / "Tracks" / "both.trk", "install");
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "tracks/hidden.trk", "")));
    const auto session = fixture.start({true, false}, {std::string(kContentScriptCapability)});
    CHECK(session != nullptr);
    if (!session)
        return;
    std::vector<ContentFolderLayer> layers;
    CHECK(succeeded(contentFolderLayers(*session, fixture.release(), "Some Game", nullptr, layers)));
    CHECK(layers.size() == 2);
    if (layers.size() != 2)
        return;

    // The view: the layers up to the top asked for over the release, the
    // install's files over the CD's, a layer's hidden names never seen.
    const ContentScriptFiles below = contentFolderScriptFiles(fixture.release(), layers, 0);
    CHECK(read(below, "asset") == "alpha" && read(below, "tracks/cd-only.trk") == "cd");
    CHECK(read(below, "only-base") == "base" && read(below, "tracks/hidden.trk") == "cd");
    CHECK(read(below, "tracks/both.trk") == "install");
    CHECK(read(below, "reluva.mod.ini") == "[mod]\nschema=1\nname=Alpha\nversion=1\n");
    const ContentScriptFiles all = contentFolderScriptFiles(fixture.release(), layers, 1);
    CHECK(read(all, "Asset") == "beta");
    CHECK(read(contentFolderScriptFiles({fixture.cd}, {}, static_cast<size_t>(-1)), "asset") == "cd");
    auto listed = below.list("tracks/");
    // Each folder's names: the script's run makes them one list.
    std::sort(listed.begin(), listed.end());
    listed.erase(std::unique(listed.begin(), listed.end()), listed.end());
    CHECK((listed == std::vector<std::string>{"both.trk", "cd-only.trk", "hidden.trk"}));

    ContentCodeReview review;
    CHECK(succeeded(reviewContentScripts(*session, 4096, review)));
    CHECK(review.items().size() == 1);
    if (review.items().size() != 1)
        return;
    ContentSession approved;
    CHECK(succeeded(approveContentCode(review, *session, approved)));
    ContentScriptLimits limits;
    limits.scriptBytes = 64 * 1024;
    limits.memoryBytes = 4 * 1024 * 1024;
    limits.steps = 2'000'000;
    limits.readBytes = 1024;
    limits.readFiles = 8;
    limits.writeBytes = 1024;
    limits.writeFiles = 4;
    limits.storedBytes = 64;
    limits.writable = [](std::string_view) { return true; };
    const ContentFolderScripts run{limits, "nfs", tmp / "saves", tmp / "saves" / "cache"};
    std::vector<std::string> log;
    CHECK(succeeded(runContentFolderScripts(approved, fixture.release(), run, layers, log)));
    CHECK((log == std::vector<std::string>{"Alpha: built"}));
    // Just above its mod: Beta's still wins.
    CHECK(layers.size() == 3 && layers[1].folder.parent_path() == run.cache);
    if (layers.size() != 3)
        return;
    CHECK(same(layers[0].folder, fixture.mods / "alpha") && same(layers[2].folder, fixture.mods / "beta"));
    CHECK(contentDeletionHides(layers[1].hidden, "tracks/hidden.trk"));
    const ContentScriptFiles after = contentFolderScriptFiles(fixture.release(), layers, 2);
    CHECK(read(after, "made.txt") == "alpha cd" && read(after, "asset") == "beta");
    CHECK(read(contentFolderScriptFiles(fixture.release(), layers, 1), "asset") == "script");

    // A mod not among the layers: nothing changes.
    std::vector<ContentFolderLayer> others{layers[2]};
    const Error missing = runContentFolderScripts(approved, fixture.release(), run, others, log);
    CHECK(missing && missing.message == "Alpha's script: its mod isn't in the profile" && others.size() == 1);
}

void testLayeredPaths(const stdfs::path &tmp) {
    const stdfs::path release = tmp / "release";
    const stdfs::path low = tmp / "low";
    const stdfs::path high = tmp / "high";
    writeFile(release / "Data" / "Both.txt", "release");
    writeFile(release / "Data" / "Only.txt", "release");
    writeFile(release / "Hidden.txt", "release");
    writeFile(low / "data" / "both.txt", "low");
    writeFile(low / "Hidden.txt", "low");
    writeFile(high / "Hidden.txt", "high");
    writeFile(high / "Gone" / "x.txt", "high");
    writeFile(high / "DATA" / "BOTH.TXT", "high");
    writeFile(high / "reluva.mod.ini", "[mod]");
    writeFile(high / ".rms-stage-1" / "a.txt", "staged");
    // A choice of what's below the high layer leaves its file out, by name
    // or by a folder whole.
    const std::vector<ContentFolderLayer> layers = {{low, {}}, {high, {"hidden.txt", "gone/"}}};
    const auto at = [&](std::string_view name) {
        const auto found = findLayeredPath(release, layers, name);
        return found ? *found : stdfs::path();
    };
    CHECK(same(at("data\\both.txt"), high / "DATA" / "BOTH.TXT"));
    CHECK(same(at("DATA/ONLY.TXT"), release / "Data" / "Only.txt"));
    CHECK(same(at("hidden.txt"), low / "Hidden.txt"));
    CHECK(at("gone/x.txt").empty() && at("missing.txt").empty());
    CHECK(at("reluva.mod.ini").empty() && at(".rms-stage-1/a.txt").empty());
    // A folder is the highest's that has one; the top is the release.
    CHECK(same(at("Data"), high / "DATA") && same(at(""), release));
    // Never out of a folder: a listing has no "..".
    CHECK(at("..\\release\\Hidden.txt").empty() && at("../release/Hidden.txt").empty());
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_folders", {
                                                                           {"layers", testLayers},
                                                                           {"patches", testPatches},
                                                                           {"official layers", testOfficialLayers},
                                                                           {"scripts", testScripts},
                                                                           {"layered paths", testLayeredPaths},
                                                                       });
