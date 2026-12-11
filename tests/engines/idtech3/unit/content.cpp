// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// id Tech 3 unit tests: the game's files under a mod profile's launch
// session (mountContentGame, fs_game names, the Mods screens' list).

#include "engines/idtech3/filesystem.h"
#include "engines/registry.h"

#include "tests/support/content_acceptance.h"
#include "tests/support/content_fixture.h"
#include "tests/support/zip_writer.h"

using namespace reluva;
using namespace reluva::idtech3;
using namespace reluva::test;

namespace {

void writePak(const std::filesystem::path &path, const std::string &name, const std::string &text) {
    writeFile(path, buildZip({{name, toBytes(text), {}}}));
}

// The fixture's game as an Elite Force install: baseEF with a pak and a
// loose file, and a mod folder of its own that no profile names.
void makeInstall(const ContentFixture &fixture) {
    writePak(fixture.game / "baseEF" / "pak0.pk3", "scripts/base.txt", "pak");
    writeFile(fixture.game / "baseEF" / "scripts" / "loose.txt", "base");
    writePak(fixture.game / "othermod" / "pak0.pk3", "secret.txt", "othermod");
    writePak(fixture.mods / "campaign" / "pak0.pk3", "maps/campaign.bsp", "campaign");
    writePak(fixture.mods / "campaign" / "pak1.pk3", "scripts/base.txt", "campaign");
    writeFile(fixture.mods / "campaign" / "description.txt",
              "The Campaign: what the Mods screen shows of it, to 48 bytes");
    writePak(fixture.mods / "alpha" / "zz.pk3", "scripts/loose.txt", "alpha pak");
    writePak(fixture.mods / "Story" / "pak0.pk3", "maps/story.bsp", "story");
}

std::shared_ptr<const ContentSession> startNative(ContentFixture &fixture, std::vector<std::string> capabilities = {}) {
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.story, true)));
    CHECK(succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    return fixture.start({true, true}, std::move(capabilities));
}

void testSessionMount(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    const auto session = startNative(fixture);
    if (!session)
        return;
    NativeContentBridge content;
    CHECK(succeeded(content.bind(session, nativeModNamer("baseEF"))));
    std::vector<std::string> warnings;
    SearchSet set;
    CHECK(succeeded(mountContentGame(set, fixture.game, tmp / "home", "baseEF", content, warnings)));
    CHECK(warnings.empty());

    // The selected mod's paks over the base game's, in their own order;
    // an overlay's loose files over its own paks.
    CHECK(readFile(set, "maps/campaign.bsp") == "campaign");
    CHECK(readFile(set, "scripts/base.txt") == "campaign");
    // The profile's order decides between overlays and the mod: campaign
    // was enabled last.
    CHECK(readFile(set, "asset") == "campaign");
    CHECK(readFile(set, "scripts/loose.txt") == "alpha pak");
    // Nothing else: not the other native mod, the install's own mod
    // folder, a mod not enabled, or a manifest.
    CHECK(!set.has("maps/story.bsp") && !set.has("secret.txt") && !set.has("secret"));
    CHECK(!set.has("reluva.mod.ini"));

    // Downloads stay above everything a session mounts.
    auto download = std::make_unique<DirectoryArchive>();
    CHECK(!download->open(fixture.mods / "unused"));
    set.add(std::move(download), kDownloadPriority);
    CHECK(set.find("secret") == set.archives()[0]);

    // The Mods screens list the profile's native mods only.
    const auto mods = listContentMods(content);
    CHECK(mods.size() == 2);
    if (mods.size() == 2) {
        CHECK(mods[0].name == "campaign" && mods[0].description == "The Campaign: what the Mods screen shows of it, ");
        CHECK(mods[1].name == "Story" && mods[1].description == "Story");
    }
    const auto installed = listMods(fixture.game, "baseEF");
    CHECK(installed.size() == 1 && installed[0].name == "othermod");

    // Switching to the other mod, as fs_game and a restart do.
    CHECK(succeeded(content.select("story")));
    CHECK(succeeded(mountContentGame(set, fixture.game, tmp / "home", "baseEF", content, warnings)));
    CHECK(readFile(set, "maps/story.bsp") == "story" && !set.has("maps/campaign.bsp"));
    CHECK(readFile(set, "scripts/base.txt") == "pak");
}

void testHomeFolders(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    const auto session = startNative(fixture);
    if (!session)
        return;
    NativeContentBridge content;
    CHECK(succeeded(content.bind(session, nativeModNamer("baseEF"))));
    // What the game wrote to the save folder: for the base game, for the
    // mod played, and for one the profile doesn't have.
    const auto home = tmp / "home";
    writeFile(home / "baseEF" / "downloaded.txt", "base download");
    writeFile(home / "campaign" / "scripts" / "base.txt", "home campaign");
    writeFile(home / "othermod" / "secret.txt", "home othermod");
    std::vector<std::string> warnings;
    SearchSet set;
    CHECK(succeeded(mountContentGame(set, fixture.game, home, "baseEF", content, warnings)));
    CHECK(readFile(set, "downloaded.txt") == "base download");
    CHECK(readFile(set, "scripts/base.txt") == "home campaign");
    CHECK(!set.has("secret.txt"));

    // Unbound, nothing is mounted and the set is left as it was.
    NativeContentBridge none;
    CHECK(mountContentGame(set, fixture.game, home, "baseEF", none, warnings));
    CHECK(readFile(set, "scripts/base.txt") == "home campaign");
}

void testFsGameNames(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    // A registered mod in a folder fs_game can't name.
    writeFile(fixture.mods / "elsewhere" / "BaseEF" / "reluva.mod.ini", "[mod]\nschema=1\ntype=native\n");
    std::string clash;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "elsewhere" / "BaseEF", clash)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, clash, true)));
    const auto session = fixture.start();
    if (!session)
        return;
    NativeContentBridge content;
    CHECK(content.bind(session, nativeModNamer("baseEF")) && !content.active());
    // The default namer takes it: only the engine knows the rule.
    CHECK(succeeded(content.bind(session)));
}

// The adapter obligations (tests/support/content_acceptance.h), with game
// code in the base game and in mods, and a marker in everything a profile
// must not reach.
void testObligations(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    writePak(fixture.game / "baseEF" / "pak2.pk3", "vm/qagame.qvm", "base code");
    writePak(fixture.game / "othermod" / "pak1.pk3", "marker.txt", "MARKER");
    writeFile(fixture.mods / "unused" / "marker.txt", "MARKER");
    writePak(fixture.mods / "Story" / "pak1.pk3", "scripts/story.txt", "MARKER");
    writePak(fixture.mods / "campaign" / "pak2.pk3", "vm/cgame.qvm", "campaign code");
    writeFile(fixture.mods / "alpha" / "vm" / "qagame.qvm", "alpha code");
    const auto home = tmp / "home";
    writeFile(home / "baseEF" / "downloaded.txt", "download");
    const auto sources = snapshotFiles({fixture.game, fixture.mods});
    const auto trusted = std::vector<std::filesystem::path>{fixture.game / "baseEF", home};

    // Identical behaviour: a profile without mods gives what no profile gives.
    std::string empty;
    CHECK(succeeded(fixture.manager.createProfile("Empty", empty)));
    CHECK(succeeded(fixture.manager.select(empty)));
    std::vector<std::string> warnings;
    SearchSet vanilla;
    CHECK(succeeded(mountGame(vanilla, fixture.game, home, "baseEF", "", warnings)));
    NativeContentBridge content;
    SearchSet set;
    if (const auto session = fixture.start()) {
        CHECK(succeeded(content.bind(session, nativeModNamer("baseEF"))));
        CHECK(succeeded(mountContentGame(set, fixture.game, home, "baseEF", content, warnings)));
    }
    expectNone(checkSameFiles(vanilla, set), "same as without RMS");

    // Then the full profile, through every way the game reaches files:
    // the search set, the Mods screens' list, fs_game switches.
    CHECK(succeeded(fixture.manager.select(fixture.profile)));
    const auto session = startNative(fixture);
    if (!session)
        return;
    const auto everything = snapshotFiles({tmp});
    CHECK(succeeded(content.bind(session, nativeModNamer("baseEF"))));
    for (const std::string mod : {"campaign", "", "campaign"}) {
        CHECK(succeeded(content.select(mod)));
        CHECK(succeeded(mountContentGame(set, fixture.game, home, "baseEF", content, warnings)));
        expectNone(checkCoherentEnumeration(set), "coherent enumeration");
        expectNone(checkMarkerAbsent(set, "MARKER"), "disabled content absent");
        expectNone(checkCodeOrigins(set, isGameCode, trusted), "code only through review");
    }
    CHECK(readFile(set, "vm/qagame.qvm") == "base code" && !set.has("vm/cgame.qvm"));
    // Story is in the profile but not selected; othermod in no profile.
    for (const auto &mod : listContentMods(content))
        CHECK(mod.name == "campaign" || mod.name == "Story");
    CHECK(!content.allows("othermod") && content.select("othermod"));
    expectNone(checkUnchanged(sources, snapshotFiles({fixture.game, fixture.mods})), "sources unchanged");
    // Mounting, reading and switching write nothing anywhere.
    expectNone(checkChangesWithin(everything, snapshotFiles({tmp}), {}), "writes contained");
}

// A mod's game code once the player agreed to it, and only that: read as
// reviewed, and code that couldn't be reviewed still left out.
void testReviewedCode(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    writePak(fixture.game / "baseEF" / "pak2.pk3", "vm/qagame.qvm", "base code");
    writeFile(fixture.mods / "campaign" / "reluva.mod.ini",
              "[mod]\nschema=1\nid=campaign\nname=Campaign\ntype=native\nversion=2.0\n");
    writePak(fixture.mods / "campaign" / "pak2.pk3", "vm/cgame.qvm", "campaign code");
    writeFile(fixture.mods / "alpha" / "vm" / "qagame.qvm", "alpha code");
    const auto session = startNative(fixture, {std::string(kContentCodeCapability)});
    if (!session)
        return;
    ContentCodeReview review;
    CHECK(succeeded(reviewGameCode(*session, review)));
    CHECK(review.items().size() == 1 && review.refused().size() == 1);
    if (review.items().size() == 1)
        CHECK(review.items()[0].mod == "Campaign" && review.items()[0].version == "2.0" &&
              review.items()[0].name == "vm/cgame.qvm" && review.items()[0].container == fixture.campaign + "/3");
    const auto home = tmp / "home";
    const auto trusted = std::vector<std::filesystem::path>{fixture.game / "baseEF", home};
    std::vector<std::string> warnings;
    SearchSet set;
    NativeContentBridge content;
    CHECK(succeeded(content.bind(session, nativeModNamer("baseEF"))));
    CHECK(succeeded(mountContentGame(set, fixture.game, home, "baseEF", content, warnings)));
    CHECK(!set.has("vm/cgame.qvm") && readFile(set, "vm/qagame.qvm") == "base code");

    const auto items = review.items();
    ContentSession approved;
    CHECK(succeeded(approveContentCode(review, *session, approved)));
    const auto agreed = std::make_shared<const ContentSession>(std::move(approved));
    CHECK(succeeded(content.bind(agreed, nativeModNamer("baseEF"))));
    CHECK(succeeded(mountContentGame(set, fixture.game, home, "baseEF", content, warnings)));
    CHECK(readFile(set, "vm/cgame.qvm") == "campaign code" && readFile(set, "vm/qagame.qvm") == "base code");
    const auto isApproved = [&](const std::string &name, const std::vector<uint8_t> &bytes) {
        return std::any_of(items.begin(), items.end(), [&](const ContentCodeItem &item) {
            const auto code = agreed->approvedCode(item.container, name);
            return code && *code == bytes;
        });
    };
    expectNone(checkCodeOrigins(set, isGameCode, trusted, isApproved), "code only through review");
    CHECK(checkCodeOrigins(set, isGameCode, trusted).size() == 1);
    expectNone(checkCoherentEnumeration(set), "coherent enumeration");

    // Holomatch offers its mods' code for review.
    GameTarget target;
    target.engineId = "idtech3";
    target.gameId = "stvef";
    target.path = fixture.game;
    const MetaEngine *meta = findEngine("idtech3");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    const auto game = meta->contentGame(target);
    CHECK(std::find(game.capabilities.begin(), game.capabilities.end(), kContentCodeCapability) !=
          game.capabilities.end());
    ContentCodeReview again;
    CHECK(succeeded(meta->reviewContentCode(*session, again)) && again.items().size() == 1);
}

// Each mod profile's own saves, beside the game's.
void testSavePaths(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    GameTarget target;
    target.target = "Elite Force";
    setSavePaths(target, tmp / "games");
    CHECK(target.savePath == tmp / "games" / "Elite Force" && target.gameSavePath == target.savePath);
    target.content = fixture.start();
    if (!target.content)
        return;
    setSavePaths(target, tmp / "games");
    CHECK(target.gameSavePath == tmp / "games" / "Elite Force");
    CHECK(target.savePath == target.gameSavePath / "profiles" / fixture.profile);
    std::string other;
    CHECK(succeeded(fixture.manager.createProfile("Other", other)));
    CHECK(succeeded(fixture.manager.select(other)));
    target.content = fixture.start();
    if (!target.content)
        return;
    setSavePaths(target, tmp / "games");
    CHECK(target.savePath == target.gameSavePath / "profiles" / other && other != fixture.profile);
}

} // namespace

static const reluva::test::Suite kSuite("idtech3.unit.content", {
                                                                    {"session mount", testSessionMount},
                                                                    {"home folders", testHomeFolders},
                                                                    {"fs_game names", testFsGameNames},
                                                                    {"adapter obligations", testObligations},
                                                                    {"reviewed code", testReviewedCode},
                                                                    {"save paths", testSavePaths},
                                                                });
