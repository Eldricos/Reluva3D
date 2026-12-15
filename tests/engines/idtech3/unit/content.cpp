// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// id Tech 3 unit tests: the game's files under a mod profile's launch
// session (mountContentGame, fs_game names, the Mods screens' list).

#include "engines/content_start.h"
#include "engines/idtech3/filesystem.h"
#include "engines/idtech3/games.h"
#include "engines/idtech3/pure.h"
#include "engines/registry.h"

#include "tests/support/content_acceptance.h"
#include "tests/support/content_fixture.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <fstream>
#include <iterator>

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
    const auto trusted = std::vector<std::filesystem::path>{fixture.game / "baseEF"};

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
    // Code a server sent, which a profile runs only once agreed to.
    writePak(home / "baseEF" / "zz-download.pk3", "vm/ui.qvm", "downloaded code");
    writePak(home / "campaign" / "zz-download.pk3", "vm/ui.qvm", "downloaded code");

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
    CHECK(readFile(set, "vm/qagame.qvm") == "base code" && !set.has("vm/cgame.qvm") && !set.has("vm/ui.qvm"));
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
    // Downloaded into the save folder: the base game's, a native mod's the
    // profile may switch to, and one it can't.
    const auto home = tmp / "home";
    writePak(home / "baseEF" / "dl.pk3", "vm/ui.qvm", "downloaded code");
    writePak(home / "Story" / "dl.pk3", "vm/ui.qvm", "story download");
    writePak(home / "othermod" / "dl.pk3", "vm/ui.qvm", "othermod download");
    const auto session = startNative(fixture, {std::string(kContentCodeCapability)});
    if (!session)
        return;
    ContentCodeReview review;
    CHECK(succeeded(reviewGameCode(*session, home, "baseEF", review)));
    CHECK(review.items().size() == 3 && review.refused().size() == 1);
    if (review.items().size() == 3) {
        const auto &mod = review.items()[0];
        CHECK(mod.mod == "Campaign" && mod.version == "2.0" && mod.name == "vm/cgame.qvm" &&
              mod.container == fixture.campaign + "/3");
        const auto &downloaded = review.items()[1];
        CHECK(downloaded.mod == "From the save folder, baseEF/dl.pk3" && downloaded.version.empty() &&
              downloaded.localId.empty() && downloaded.name == "vm/ui.qvm" &&
              downloaded.container == "home:baseef/dl.pk3" && downloaded.size == 15);
        CHECK(review.items()[2].container == "home:story/dl.pk3");
    }
    const auto trusted = std::vector<std::filesystem::path>{fixture.game / "baseEF"};
    std::vector<std::string> warnings;
    SearchSet set;
    NativeContentBridge content;
    CHECK(succeeded(content.bind(session, nativeModNamer("baseEF"))));
    CHECK(succeeded(mountContentGame(set, fixture.game, home, "baseEF", content, warnings)));
    CHECK(!set.has("vm/cgame.qvm") && !set.has("vm/ui.qvm") && readFile(set, "vm/qagame.qvm") == "base code");
    // The pure check and downloads still see the mods' paks through the gate.
    const auto *pak = asPak(set.find("maps/campaign.bsp"));
    CHECK(pak && std::filesystem::path(pak->describe()).filename() == "pak0.pk3");

    // Changed after the question: what was shown is what runs.
    writePak(home / "baseEF" / "dl.pk3", "vm/ui.qvm", "changed download");
    const auto items = review.items();
    ContentSession approved;
    CHECK(succeeded(approveContentCode(review, *session, approved)));
    const auto agreed = std::make_shared<const ContentSession>(std::move(approved));
    CHECK(succeeded(content.bind(agreed, nativeModNamer("baseEF"))));
    CHECK(succeeded(mountContentGame(set, fixture.game, home, "baseEF", content, warnings)));
    CHECK(readFile(set, "vm/cgame.qvm") == "campaign code" && readFile(set, "vm/qagame.qvm") == "base code");
    CHECK(readFile(set, "vm/ui.qvm") == "downloaded code");
    // Downloaded while playing: gated until the next start.
    {
        auto zip = std::make_unique<ZipArchive>();
        writePak(home / "baseEF" / "later.pk3", "vm/ui.qvm", "later download");
        CHECK(!zip->open(home / "baseEF" / "later.pk3"));
        const std::string container = homeCodeContainer(home, *zip);
        CHECK(container == "home:baseef/later.pk3");
        SearchSet later;
        later.add(gateContentCode(std::move(zip), *agreed, container, isGameCode), 1);
        CHECK(!later.has("vm/ui.qvm"));
        std::filesystem::remove(home / "baseEF" / "later.pk3");
    }
    const auto isApproved = [&](const std::string &name, const std::vector<uint8_t> &bytes) {
        return std::any_of(items.begin(), items.end(), [&](const ContentCodeItem &item) {
            const auto code = agreed->approvedCode(item.container, name);
            return code && *code == bytes;
        });
    };
    expectNone(checkCodeOrigins(set, isGameCode, trusted, isApproved), "code only through review");
    CHECK(checkCodeOrigins(set, isGameCode, trusted).size() == 2);
    expectNone(checkCoherentEnumeration(set), "coherent enumeration");

    // Holomatch offers its mods' code for review.
    GameTarget target;
    target.engineId = "idtech3";
    target.gameId = "stvef";
    target.path = fixture.game;
    target.savePath = home;
    const MetaEngine *meta = findEngine("idtech3");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    const auto game = meta->contentGame(target);
    CHECK(std::find(game.capabilities.begin(), game.capabilities.end(), kContentCodeCapability) !=
          game.capabilities.end());
    ContentCodeReview again;
    CHECK(succeeded(meta->reviewContentCode(target, *session, again)) && again.items().size() == 3);
}

// What Session decides from a profile: the mod it starts with, where a
// restart may switch, which servers it joins, and where settings come from.
void testSessionChoices(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    NativeContentBridge none;
    std::string refused;
    CHECK(startingMod(none, "MyMod", "baseEF") == "MyMod" && startingMod(none, "baseef", "baseEF").empty());
    CHECK(switchedMod(none, "othermod", "baseEF", refused) == "othermod" && refused.empty());
    CHECK(serverModRefusal(nullptr, "othermod").empty());

    const auto session = startNative(fixture);
    if (!session)
        return;
    NativeContentBridge content;
    CHECK(succeeded(content.bind(session, nativeModNamer("baseEF"))));
    // The profile's mod, whatever the entry's Mod setting says.
    CHECK(startingMod(content, "othermod", "baseEF") == "campaign");
    CHECK(switchedMod(content, "Story", "baseEF", refused) == "Story" && refused.empty());
    CHECK(switchedMod(content, "othermod", "baseEF", refused) == "Story" && !refused.empty());
    CHECK(switchedMod(content, "STORY", "baseEF", refused) == "Story" && refused.empty());
    CHECK(switchedMod(content, "campaign", "baseEF", refused) == "campaign" && refused.empty());

    const auto allowed = [&](const std::string &mod) { return content.allows(mod); };
    CHECK(serverModRefusal(allowed, "Story").empty() && serverModRefusal(allowed, "campaign").empty());
    CHECK(serverModRefusal(allowed, "othermod") ==
          "This server plays the mod othermod, which the selected mod profile doesn't include");
    const auto noBase = [](const std::string &mod) { return !mod.empty(); };
    CHECK(serverModRefusal(noBase, "") ==
          "This server plays the game without mods, which the selected mod profile doesn't include");

    // A mod's settings, else its profile's, else the game's outside any profile.
    const auto shared = tmp / "saves";
    const auto home = shared / "profiles" / "p";
    const auto own = home / "mods" / "campaign";
    CHECK(settingsFolder(own, "campaign", home, shared) == shared);
    CHECK(settingsFolder(home, "", home, shared) == shared);
    CHECK(settingsFolder(home, "", home, {}) == home);
    writeFile(shared / "reluva.cfg", "");
    CHECK(settingsFolder(own, "campaign", home, shared) == shared);
    writeFile(home / "reluva.cfg", "");
    CHECK(settingsFolder(own, "campaign", home, shared) == home);
    CHECK(settingsFolder(home, "", home, shared) == home);
    // Without a mod, the game's own folder isn't consulted.
    CHECK(settingsFolder(own, "", home, shared) == shared);
    writeFile(own / "reluva.cfg", "");
    CHECK(settingsFolder(own, "campaign", home, shared) == own);
    // Without a mod, a mod folder's settings aren't the game's.
    CHECK(settingsFolder(own, "", tmp / "elsewhere", shared) == own);
}

// The launcher's start, through both questions, with Elite Force's code review.
void testContentStart(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    writeFile(fixture.mods / "campaign" / "reluva.mod.ini",
              "[mod]\nschema=1\nid=campaign\nname=Campaign\ntype=native\nversion=2.0\n");
    writePak(fixture.mods / "campaign" / "pak2.pk3", "vm/cgame.qvm", "campaign code");
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    const MetaEngine *meta = findEngine("idtech3");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    GameTarget target;
    target.engineId = "idtech3";
    target.gameId = "stvef";
    target.description = "Elite Force";
    target.target = "Elite Force";
    target.path = fixture.game;

    ContentStart start;
    CHECK(start.step() == ContentStart::Step::kIdle && !start.take() && !start.target());
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kCode);
    CHECK(start.code() && start.code()->items().size() == 1 && !start.review());
    CHECK(start.target() && start.target()->content);
    // Out of turn, an answer changes nothing.
    CHECK(start.acceptWarnings() == ContentStart::Step::kCode && !start.take());
    CHECK(start.runCode(true) == ContentStart::Step::kLaunch && !start.code());
    auto launched = start.take();
    CHECK(launched && launched->content && launched->content->hasApprovedCode());
    // The profile's save folder, and what was downloaded into it asked about too.
    const auto saves = tmp / "games" / "Elite Force" / "profiles" / fixture.profile;
    CHECK(launched && launched->savePath == saves && launched->gameSavePath == tmp / "games" / "Elite Force");
    writePak(saves / "baseEF" / "dl.pk3", "vm/ui.qvm", "downloaded code");
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kCode);
    CHECK(start.code() && start.code()->items().size() == 2);
    start.cancel();
    std::filesystem::remove(saves / "baseEF" / "dl.pk3");
    CHECK(start.step() == ContentStart::Step::kIdle && !start.take());

    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kCode);
    CHECK(start.runCode(false) == ContentStart::Step::kLaunch);
    launched = start.take();
    CHECK(launched && launched->content && !launched->content->hasApprovedCode());

    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kCode);
    start.cancel();
    CHECK(start.step() == ContentStart::Step::kIdle && !start.take() && !start.target());
    CHECK(start.runCode(true) == ContentStart::Step::kIdle);

    // Changed after the question: nothing starts.
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kCode);
    writePak(fixture.mods / "campaign" / "pak2.pk3", "vm/cgame.qvm", "changed code!");
    CHECK(start.runCode(true) == ContentStart::Step::kFailed && !start.error().empty() && !start.take());
    CHECK(start.target() && start.target()->description == "Elite Force");

    // Warnings first, then the code.
    writeFile(fixture.mods / "alpha" / "reluva.mod.ini", "[mod]\nschema=1\nname=Alpha\n[conflicts]\nsoft=campaign\n");
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kWarnings &&
          start.error().empty());
    CHECK(start.review() && start.review()->hasWarnings() && !start.code());
    CHECK(start.runCode(true) == ContentStart::Step::kWarnings);
    CHECK(start.acceptWarnings() == ContentStart::Step::kCode && !start.review());
    CHECK(start.runCode(false) == ContentStart::Step::kLaunch && start.take());

    // Only code that can't run: still said, with Start alone.
    writeFile(fixture.mods / "alpha" / "reluva.mod.ini", "[mod]\nschema=1\nname=Alpha\n");
    std::filesystem::remove(fixture.mods / "campaign" / "pak2.pk3");
    writeFile(fixture.mods / "alpha" / "vm" / "qagame.qvm", "alpha code");
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kCode);
    CHECK(start.code() && start.code()->items().empty() && start.code()->refused().size() == 1);
    CHECK(start.runCode(true) == ContentStart::Step::kLaunch);
    launched = start.take();
    CHECK(launched && launched->content && !launched->content->hasApprovedCode());

    // No code: straight to launch. No profile: the game as it is.
    std::filesystem::remove(fixture.mods / "alpha" / "vm" / "qagame.qvm");
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kLaunch);
    launched = start.take();
    CHECK(launched && launched->content);
    CHECK(succeeded(fixture.manager.select("")));
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kLaunch);
    launched = start.take();
    CHECK(launched && !launched->content && launched->official.empty());

    // Without a profile, the release the game was given, or none if it can't be had.
    OfficialLayerPlan plan;
    plan.id = "patch-1.2";
    plan.kind = ContentKind::kOfficialPatch;
    plan.sourceRelease = "1.0";
    plan.resultRelease = "1.2";
    plan.files = {{"baseEF/pak1.pk3", [](const std::filesystem::path &to) {
                       writePak(to, "scripts/base.txt", "patch");
                       return Error::success();
                   }}};
    OfficialLayerManifest manifest;
    CHECK(succeeded(storeOfficialLayer(fixture.manager.officialStore(), plan, manifest)));
    CHECK(succeeded(fixture.manager.setTargetOfficial({"patch-1.2"})));
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kLaunch);
    launched = start.take();
    CHECK(launched && !launched->content && launched->official.size() == 1 && launched->official[0].id == "patch-1.2");
    CHECK(succeeded(fixture.manager.setTargetOfficial({"gone"})));
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kFailed &&
          !start.error().empty() && !start.take());
}

// A profile's official layers: the game's own code, mounted without a question.
void testOfficialSession(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    auto game = baseContentGame("idtech3", "stvef", "install", {true, true});
    game.capabilities = {std::string(kContentCodeCapability)};
    OfficialLayerPlan plan;
    plan.id = "patch-1.2";
    plan.kind = ContentKind::kOfficialPatch;
    plan.sourceRelease = game.release;
    plan.resultRelease = "1.2";
    plan.files = {{"baseEF/pak1.pk3",
                   [](const std::filesystem::path &to) {
                       writePak(to, "vm/qagame.qvm", "patch code");
                       return Error::success();
                   }},
                  {"efgamex86.dll",
                   [](const std::filesystem::path &to) {
                       writeFile(to, "patched code");
                       return Error::success();
                   }},
                  // Outside its game folder, where a mod's would be asked about.
                  {"vm/ui.qvm", [](const std::filesystem::path &to) {
                       writeFile(to, "loose code");
                       return Error::success();
                   }}};
    OfficialLayerManifest manifest;
    CHECK(succeeded(storeOfficialLayer(fixture.manager.officialStore(), plan, manifest)));
    const auto session = fixture.startGame(game, {"patch-1.2"});
    if (!session)
        return;
    ContentCodeReview review;
    CHECK(succeeded(reviewGameCode(*session, tmp / "home", "baseEF", review)));
    CHECK(review.items().empty() && review.refused().empty());
    NativeContentBridge content;
    CHECK(succeeded(content.bind(session, nativeModNamer("baseEF"))));
    std::vector<std::string> warnings;
    SearchSet set;
    CHECK(succeeded(mountContentGame(set, fixture.game, tmp / "home", "baseEF", content, warnings)));
    CHECK(readFile(set, "vm/qagame.qvm") == "patch code" && readFile(set, "scripts/base.txt") == "pak");
}

std::string fileText(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// Phase 4's obligations for Elite Force: an import kept as layers plays
// each release exactly as the same folder installed flat, and nothing
// it didn't choose.
void testOfficialObligations(const std::filesystem::path &tmp) {
    const auto flat = tmp / "flat";
    writePak(flat / "baseEF" / "pak0.pk3", "scripts/a.txt", "1.0");
    writeFile(flat / "baseEF" / "scripts" / "loose.txt", "loose");
    writePak(flat / "baseEF" / "pak1.pk3", "scripts/a.txt", "1.1");
    writePak(flat / "baseEF" / "pak2.pk3", "scripts/b.txt", "1.2");
    writePak(flat / "baseEF" / "pak3.pk3", "maps/holodeck.bsp", "MARKER-XP");
    writeFile(flat / "efgamex86.dll", "1.1 code");
    writeFile(flat / "efuix86.dll", "1.1 menus");
    writeFile(flat / "expansion" / "efgamex86.dll", "expansion code");
    writeFile(flat / "expansion" / "efuix86.dll", "expansion menus");
    const auto import = tmp / "import";
    std::filesystem::copy(flat, import, std::filesystem::copy_options::recursive);

    OfficialLayerSplit patch;
    patch.plan.id = kPatchLayer;
    patch.plan.kind = ContentKind::kOfficialPatch;
    patch.plan.sourceRelease = "1.0";
    patch.plan.resultRelease = "1.2";
    patch.plan.executables = {{kSpGameRole, "efgamex86.dll"}, {kSpUiRole, "efuix86.dll"}};
    patch.files = {{"baseEF/pak1.pk3", import / "baseEF" / "pak1.pk3"},
                   {"baseEF/pak2.pk3", import / "baseEF" / "pak2.pk3"},
                   {"efgamex86.dll", import / "efgamex86.dll"},
                   {"efuix86.dll", import / "efuix86.dll"}};
    OfficialLayerSplit expansion = patch;
    expansion.plan.id = kExpansionLayer;
    expansion.plan.kind = ContentKind::kOfficialExpansion;
    expansion.plan.sourceRelease = "1.2";
    expansion.plan.resultRelease = "1.2-expansion";
    expansion.files = {{"baseEF/pak3.pk3", import / "baseEF" / "pak3.pk3"},
                       {"efgamex86.dll", import / "expansion" / "efgamex86.dll"},
                       {"efuix86.dll", import / "expansion" / "efuix86.dll"}};
    const auto store = tmp / "official";
    std::vector<OfficialLayerManifest> stored;
    CHECK(succeeded(splitOfficialLayers(store, {patch, expansion}, stored)) && stored.size() == 2);
    if (stored.size() != 2)
        return;
    std::vector<OfficialContent> layers;
    std::map<std::string, std::string> tokens;
    for (const auto &manifest : stored) {
        layers.push_back(officialContentFromLayer(store, manifest));
        tokens[manifest.id] = officialLayerToken(manifest);
    }
    const auto sources = snapshotFiles({import, store});
    const GameInfo *game = findGame("stvef");
    CHECK(game != nullptr);
    if (!game)
        return;

    // 1.2, as the patch installs it.
    const auto installed = tmp / "1.2";
    std::filesystem::copy(flat, installed, std::filesystem::copy_options::recursive);
    std::filesystem::remove(installed / "baseEF" / "pak3.pk3");
    std::filesystem::remove_all(installed / "expansion");
    std::vector<std::string> warnings;
    SearchSet without;
    CHECK(succeeded(mountGame(without, installed, {}, "baseEF", "", warnings)));
    SearchSet patched;
    CHECK(succeeded(mountGame(patched, import, {}, "baseEF", "", warnings, {}, {layers[0]})));
    expectNone(checkSameFiles(without, patched), "1.2 as installed");
    expectNone(checkMarkerAbsent(patched, "MARKER-XP"), "the Expansion Pack not chosen");
    expectNone(checkCoherentEnumeration(patched), "coherent enumeration");
    std::optional<std::filesystem::path> dir;
    CHECK(succeeded(officialSinglePlayerDir({layers[0]}, import, *game, dir)) && dir);
    if (dir)
        CHECK(fileText(*dir / "efgamex86.dll") ==
                  fileText(singlePlayerDir(installed, *game, false) / "efgamex86.dll") &&
              fileText(*dir / "efuix86.dll") == "1.1 menus");

    // With the Expansion Pack, as an import holds it.
    SearchSet with;
    CHECK(succeeded(mountGame(with, flat, {}, "baseEF", "", warnings)));
    SearchSet both;
    CHECK(succeeded(mountGame(both, import, {}, "baseEF", "", warnings, {}, layers)));
    expectNone(checkSameFiles(with, both), "1.2 with the Expansion Pack as installed");
    expectNone(checkCoherentEnumeration(both), "coherent enumeration");
    CHECK(succeeded(officialSinglePlayerDir(layers, import, *game, dir)) && dir);
    if (dir)
        CHECK(fileText(*dir / "efgamex86.dll") == fileText(singlePlayerDir(flat, *game, true) / "efgamex86.dll") &&
              fileText(*dir / "efuix86.dll") == "expansion menus");

    // 1.0: what is left in the folder, as the CD installs it.
    writePak(tmp / "cd" / "baseEF" / "pak0.pk3", "scripts/a.txt", "1.0");
    writeFile(tmp / "cd" / "baseEF" / "scripts" / "loose.txt", "loose");
    SearchSet cd;
    CHECK(succeeded(mountGame(cd, tmp / "cd", {}, "baseEF", "", warnings)));
    SearchSet original;
    CHECK(succeeded(mountGame(original, import, {}, "baseEF", "", warnings)));
    expectNone(checkSameFiles(cd, original), "1.0 as installed");

    expectNone(checkOfficialSealed(store, layers, tokens), "verified layers");
    expectNone(checkUnchanged(sources, snapshotFiles({import, store})), "sources unchanged");
}

// Official layers without a session: over the install, under the home folder.
void testOfficialMount(const std::filesystem::path &tmp) {
    writePak(tmp / "install" / "baseEF" / "pak0.pk3", "scripts/a.txt", "base");
    writeFile(tmp / "install" / "baseEF" / "scripts" / "b.txt", "base");
    writeFile(tmp / "home" / "baseEF" / "scripts" / "b.txt", "home");
    writePak(tmp / "patch" / "baseEF" / "pak1.pk3", "scripts/a.txt", "patch");
    writeFile(tmp / "patch" / "baseEF" / "scripts" / "b.txt", "patch");
    writeFile(tmp / "patch" / "efgamex86.dll", "patched code");
    writeFile(tmp / "patch" / "efuix86.dll", "patched menus");
    writeFile(tmp / "code" / "efgamex86.dll", "expansion code");
    writeFile(tmp / "more" / "baseEF" / "scripts" / "b.txt", "more");
    OfficialContent patch;
    patch.id = "patch";
    patch.folder = tmp / "patch";
    OfficialContent code;
    code.id = "code";
    code.folder = tmp / "code";
    OfficialContent more;
    more.id = "more";
    more.folder = tmp / "more";

    SearchSet set;
    std::vector<std::string> warnings;
    CHECK(succeeded(mountGame(set, tmp / "install", tmp / "home", "baseEF", "", warnings, {}, {patch, code, more})));
    CHECK(readFile(set, "scripts/a.txt") == "patch" && readFile(set, "scripts/b.txt") == "home");
    CHECK(warnings.empty());
    // Without an install nothing changes.
    CHECK(mountGame(set, tmp / "none", tmp / "home", "baseEF", "", warnings, {}, {patch}));
    CHECK(readFile(set, "scripts/a.txt") == "patch");
    CHECK(succeeded(mountGame(set, tmp / "install", tmp / "home", "baseEF", "", warnings)));
    CHECK(readFile(set, "scripts/a.txt") == "base");

    // A layer of DLLs alone has no game folder.
    ContentSearchLayer layer;
    layer.folder = tmp / "code";
    std::vector<ContentLayerArchive> archives;
    CHECK(succeeded(openOfficialLayer(layer, "baseEF", warnings, archives)) && archives.empty());
    layer.folder = tmp / "patch";
    CHECK(succeeded(openOfficialLayer(layer, "baseEF", warnings, archives)) && !archives.empty());

    // Single player runs from the layer that names its DLL last.
    const GameInfo *game = findGame("stvef");
    CHECK(game != nullptr);
    if (!game)
        return;
    std::optional<std::filesystem::path> dir = tmp;
    CHECK(succeeded(officialSinglePlayerDir({patch, code}, tmp / "install", *game, dir)) && !dir);
    patch.executables = {{kSpGameRole, "efgamex86.dll"}};
    code.executables = {{kSpGameRole, "efgamex86.dll"}};
    CHECK(succeeded(officialSinglePlayerDir({patch, code}, tmp / "install", *game, dir)) && dir == tmp / "code");
    CHECK(succeeded(officialSinglePlayerDir({patch}, tmp / "install", *game, dir)) && dir == tmp / "patch");
    // Named but not in a layer: the install's own.
    writeFile(tmp / "install" / "efgamex86.dll", "code");
    writeFile(tmp / "install" / "efuix86.dll", "menus");
    code.folder = tmp / "empty";
    CHECK(succeeded(officialSinglePlayerDir({code}, tmp / "install", *game, dir)) && dir == tmp / "install");
    code.deletions = {"efgamex86.dll"};
    CHECK(officialSinglePlayerDir({code}, tmp / "install", *game, dir));

    Release release;
    release.patch = "1.2";
    CHECK(releaseId(release) == "1.2");
    release.expansion = true;
    CHECK(releaseId(release) == "1.2-expansion");
}

// Each mod profile's own saves, beside the game's.
void testSavePaths(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    GameTarget target;
    target.target = "Elite Force";
    setSavePaths(target, tmp / "games");
    CHECK(target.savePath == tmp / "games" / "Elite Force" && target.gameSavePath == target.savePath);
    CHECK(sharedSavePath(target) == target.savePath);
    target.content = fixture.start();
    if (!target.content)
        return;
    setSavePaths(target, tmp / "games");
    CHECK(target.gameSavePath == tmp / "games" / "Elite Force");
    CHECK(target.savePath == target.gameSavePath / "profiles" / fixture.profile);
    // The CD key and the settings a profile starts from stay the game's.
    CHECK(sharedSavePath(target) == tmp / "games" / "Elite Force");
    GameTarget unset;
    unset.savePath = tmp / "saves";
    CHECK(sharedSavePath(unset) == tmp / "saves");
    std::string other;
    CHECK(succeeded(fixture.manager.createProfile("Other", other)));
    CHECK(succeeded(fixture.manager.select(other)));
    target.content = fixture.start();
    if (!target.content)
        return;
    setSavePaths(target, tmp / "games");
    CHECK(target.savePath == target.gameSavePath / "profiles" / other && other != fixture.profile);
}

// Elite Force's releases and patches, for a copy patched outside Reluva (content_capture.h).
void testOfficialFiles(const std::filesystem::path &) {
    const MetaEngine *idtech3 = findEngine("idtech3");
    CHECK(idtech3 != nullptr);
    if (!idtech3)
        return;
    const auto files = idtech3->officialFiles("stvef");
    const auto has = [&](const std::string &name, int64_t size) {
        return std::any_of(files.begin(), files.end(), [&](const FileSignature &f) {
            return f.name == name && f.size == size && f.md5.size() == 32;
        });
    };
    CHECK(has("baseEF/pak2.pk3", 12408486) && has("baseEF/pak1.pk3", 6492912));
    CHECK(has("efgamex86.dll", 966732) && has("efgamex86.dll", 974924) && has("efuix86.dll", 376904));
    CHECK(has("baseEF/pak3.pk3", 88885710) && has("expansion/efgamex86.dll", 999500) && has("efuix86.dll", 458824));
    CHECK(idtech3->officialFiles("nothing").empty());
    // And the player's CD keys, never kept from a copy.
    CHECK((idtech3->secretFiles("stvef") == std::vector<std::string>{"baseEF/efq3.key", "baseEF/expefq3.key"}));
    CHECK(idtech3->secretFiles("nothing").empty());
}

// Where a package's paks and loose files go: the game folder (P7.2c).
void testLayout(const std::filesystem::path &) {
    const MetaEngine *idtech3 = findEngine("idtech3");
    CHECK(idtech3 != nullptr);
    if (!idtech3)
        return;
    GameTarget target;
    target.gameId = "stvef";
    const auto layout = idtech3->contentLayout(target);
    CHECK(layout.has_value());
    if (!layout)
        return;
    auto check = checkContentLayout(*layout, {"zz-mod.pk3", "readme.txt"});
    CHECK(check.verdict == ContentLayoutVerdict::kAsIs && check.groups.size() == 1 && check.groups[0].root.empty());
    // As players unpack it: under the game folder, in a folder of the mod's name.
    check = checkContentLayout(*layout, {"Mod/baseEF/zz-mod.pk3", "Mod/readme.txt"});
    CHECK(check.verdict == ContentLayoutVerdict::kAsIs && check.groups.size() == 1 &&
          check.groups[0].root == "Mod/baseEF");
    // Loose files in the paks' folders, which the game reads above the paks.
    for (const std::string &file : {"maps/dm.bsp", "levelshots/dm.jpg", "real_scripts/x.txt"}) {
        check = checkContentLayout(*layout, {"Mod/" + file});
        CHECK(check.verdict == ContentLayoutVerdict::kAsIs && check.groups.size() == 1 &&
              check.groups[0].root == "Mod");
    }
    check = checkContentLayout(*layout, {"Plain/zz-mod.pk3", "Shiny/zz-mod.pk3"});
    CHECK(check.verdict == ContentLayoutVerdict::kChoose && check.groups.size() == 2);
    CHECK(checkContentLayout(*layout, {"Mod/weapons/x.dat"}).verdict == ContentLayoutVerdict::kManual);
    target.gameId = "other";
    CHECK(!idtech3->contentLayout(target));
    GameInfo other = games().front();
    other.gameId = "other";
    CHECK(!contentLayout(other));
}

} // namespace

static const reluva::test::Suite kSuite("idtech3.unit.content", {
                                                                    {"session mount", testSessionMount},
                                                                    {"home folders", testHomeFolders},
                                                                    {"fs_game names", testFsGameNames},
                                                                    {"adapter obligations", testObligations},
                                                                    {"reviewed code", testReviewedCode},
                                                                    {"save paths", testSavePaths},
                                                                    {"session choices", testSessionChoices},
                                                                    {"content start", testContentStart},
                                                                    {"official mount", testOfficialMount},
                                                                    {"official session", testOfficialSession},
                                                                    {"official obligations", testOfficialObligations},
                                                                    {"official files", testOfficialFiles},
                                                                    {"layout", testLayout},
                                                                });
