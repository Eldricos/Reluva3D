// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// id Tech 3 unit tests: the game's files under a mod profile's launch
// session (mountContentGame, fs_game names, the Mods screens' list).

#include "engines/content_start.h"
#include "common/content_fingerprint.h"
#include "common/content_patch.h"
#include "common/content_script.h"
#include "common/sha256.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/content_patch.h"
#include "engines/idtech3/eliteforce/sp_game_host.h"
#include "engines/idtech3/eliteforce/sp_ui_host.h"
#include "engines/idtech3/filesystem.h"
#include "engines/idtech3/games.h"
#include "engines/idtech3/pure.h"
#include "engines/registry.h"

#include "tests/support/content_acceptance.h"
#include "tests/support/content_fixture.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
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

    // A start's, for the mod played: the same folders, and the launcher's
    // settings as the target has them.
    GameTarget target;
    target.gameSavePath = shared;
    target.savePath = home;
    target.settings = {{"key_jump", "space"}};
    const StartedSettings modded = startedSettings(target, "campaign");
    CHECK(modded.own == own && modded.from == own && modded.launcher == target.settings);
    std::filesystem::remove(own / "reluva.cfg");
    CHECK(startedSettings(target, "campaign").from == home);
    const StartedSettings game = startedSettings(target, "");
    CHECK(game.own == home && game.from == home);
    target.savePath = shared;
    target.gameSavePath.clear();
    CHECK(startedSettings(target, "").own == shared);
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
    // As a session runs them (P7.2c): the layers', whatever the setting;
    // without layers naming them, the install's for the setting.
    std::filesystem::path played;
    CHECK(succeeded(playedSinglePlayerDir(layers, import, *game, false, played)) && dir && played == *dir);
    CHECK(succeeded(playedSinglePlayerDir({}, flat, *game, false, played)) &&
          played == singlePlayerDir(flat, *game, false) && played != singlePlayerDir(flat, *game, true));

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

// A DLL the x86 process can load, asking for 0x1000000 and movable: one
// section at 0x1001000 holding mov eax, `value`; ret.
std::string tinyDll(uint8_t value) {
    constexpr uint32_t kRaw = 0x400;
    std::string dll(kRaw + 0x200, '\0');
    auto put32 = [&](size_t at, uint32_t v) {
        for (int i = 0; i < 4; ++i)
            dll[at + size_t(i)] = char(uint8_t(v >> (8 * i)));
    };
    dll[0] = 'M';
    dll[1] = 'Z';
    put32(0x3c, 0x40);
    std::memcpy(&dll[0x40], "PE\0\0", 4);
    dll[0x44] = char(0x4c); // i386
    dll[0x45] = 0x01;
    dll[0x46] = 1;          // one section
    dll[0x54] = char(0xe0); // the optional header's size
    dll[0x57] = 0x20;       // a DLL
    const size_t opt = 0x58;
    dll[opt] = 0x0b; // PE32
    dll[opt + 1] = 0x01;
    put32(opt + 28, 0x1000000); // the image base
    put32(opt + 32, 0x1000);
    put32(opt + 36, 0x200);
    put32(opt + 56, 0x2000); // the image's size
    put32(opt + 60, kRaw);   // the headers' size
    const size_t section = opt + 0xe0;
    std::memcpy(&dll[section], ".text", 5);
    put32(section + 8, 0x200);
    put32(section + 12, 0x1000);
    put32(section + 16, 0x200);
    put32(section + 20, kRaw);
    put32(section + 36, 0x60000020); // code, run and read
    const char code[] = {char(0xb8), char(value), 0, 0, 0, char(0xc3)};
    std::memcpy(&dll[kRaw], code, sizeof code);
    return dll;
}

std::string sha256(const std::string &bytes) {
    Sha256 hash;
    hash.update(bytes.data(), bytes.size());
    return hash.hexDigest();
}

// A mod's patches to single player's DLLs (P7.2c): asked about with its
// code, against the DLLs the Expansion Pack setting runs, and applied as
// the DLL loads, wherever it was loaded.
void testSinglePlayerPatches(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    const std::string game = tinyDll(1);
    const std::string expansion = tinyDll(3);
    writeFile(fixture.game / "efgamex86.dll", game);
    writeFile(fixture.game / "efuix86.dll", tinyDll(4));
    writeFile(fixture.game / "expansion" / "efgamex86.dll", expansion);
    writeFile(fixture.game / "expansion" / "efuix86.dll", tinyDll(4));
    const std::string patch = "reluva-patch 1\nprogram " + sha256(game) + "\n1001001 01 02\n";
    writeFile(fixture.mods / "patching" / "reluva.mod.ini", "[mod]\nschema=1\nname=Patching\nversion=1\n");
    writeFile(fixture.mods / "patching" / "efgamex86.dll.rpatch", patch);
    // Not a DLL single player runs, and one of a mod not played; a mod's
    // own copy of the DLL is not the one that runs.
    writeFile(fixture.mods / "patching" / "stvoy.exe.rpatch", patch);
    writeFile(fixture.mods / "alpha" / "efgamex86.dll", tinyDll(5));
    writeFile(fixture.mods / "unused" / "efgamex86.dll.rpatch", patch);
    std::string patching;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "patching", patching)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, patching, true)));
    const MetaEngine *meta = findEngine("idtech3");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    GameTarget target;
    target.engineId = "idtech3";
    target.gameId = "stvef";
    target.path = fixture.game;
    target.settings["expansion"] = "0";
    const auto capabilities = meta->contentGame(target).capabilities;
    CHECK(std::find(capabilities.begin(), capabilities.end(), kContentPatchCapability) != capabilities.end());
    const auto session = fixture.start({true, true}, capabilities);
    CHECK(session != nullptr);
    if (!session)
        return;
    ContentCodeReview review;
    CHECK(succeeded(meta->reviewContentCode(target, *session, review)));
    CHECK(review.items().size() == 1 && review.refused().empty());
    if (review.items().size() == 1) {
        const auto &item = review.items()[0];
        CHECK(item.mod == "Patching" && item.name == "efgamex86.dll.rpatch" && item.target == "efgamex86.dll" &&
              item.targetDigest == sha256(game) && item.digest == sha256(patch));
    }
    // With the Expansion Pack, its own DLL runs, which the patch wasn't made for.
    target.settings["expansion"] = "1";
    ContentCodeReview other;
    CHECK(succeeded(meta->reviewContentCode(target, *session, other)));
    CHECK(other.items().empty() && other.refused().size() == 1);
    if (other.refused().size() == 1)
        CHECK(other.refused()[0] == "Patching, efgamex86.dll.rpatch: made for another version of efgamex86.dll");
    ContentSession approved;
    CHECK(succeeded(approveContentCode(review, *session, approved)));
    // The patches, the paks and single player's code as the start gives
    // them to the game (P8.4a): the Expansion Pack left out, as set.
    const GameInfo *info = findGame("stvef");
    CHECK(info != nullptr);
    if (!info)
        return;
    target.settings["expansion"] = "0";
    target.content = std::make_shared<ContentSession>(approved);
    ContentGameStart start;
    std::vector<std::string> printed;
    CHECK(succeeded(startContent(target, *info, start, printed)) && start.content.active() && !start.expansion);
    CHECK(start.skip == std::vector<std::string>{kExpansionPak} &&
          start.singlePlayer == singlePlayerDir(fixture.game, *info, false));
    const auto patches = start.patches;
    CHECK(patches.size() == 1 && printed.empty());
    if (patches.size() != 1)
        return;
    // Without a profile: the install's, the entry's mod, and nothing agreed to.
    GameTarget plain = target;
    plain.content.reset();
    plain.settings = {{"mod", "MyMod"}};
    CHECK(succeeded(startContent(plain, *info, start, printed)) && !start.content.active() && start.expansion);
    CHECK(start.skip.empty() && start.patches.empty() && start.scripts.empty() && start.mod == "MyMod" &&
          start.singlePlayer == singlePlayerDir(fixture.game, *info, true));

    std::string said;
    std::string failure;
    // The DLL's function's result, loaded where it asks or, with `moved`,
    // elsewhere.
    const auto run = [&](const std::vector<ContentApprovedPatch> &with, const std::string &file, bool moved,
                         uint32_t &result, const std::string &program = "efgamex86.dll") {
        x86::Cpu cpu(64u << 20);
        x86::Win32Process process(cpu);
        const x86::Win32Process::Module *module = nullptr;
        const std::vector<uint8_t> bytes(file.begin(), file.end());
        const std::string first = tinyDll(9);
        if (moved && process.load("first.dll", std::vector<uint8_t>(first.begin(), first.end()), module))
            return false;
        if (process.load(program, bytes, module) || !module || (module->base != 0x1000000) != moved)
            return false;
        said.clear();
        Error e = x86::applyContentPatches(cpu, *module, program, bytes, with,
                                           [&](const std::string &line) { said += line; });
        failure = e.message;
        return !e && !cpu.call(module->base + 0x1000, {}, result);
    };
    uint32_t result = 0;
    CHECK(run({}, game, false, result) && result == 1 && said.empty());
    CHECK(run(patches, game, false, result) && result == 2 && said == "patched by Patching: efgamex86.dll.rpatch\n");
    CHECK(run(patches, game, true, result) && result == 2);
    // The menus' DLL: left alone.
    CHECK(run(patches, game, false, result, "efuix86.dll") && result == 1 && said.empty());
    // Another DLL than the one agreed to: the load fails.
    CHECK(!run(patches, expansion, false, result));
    auto outside = patches;
    outside[0].patch.edits[0].address = 0xffffff;
    CHECK(!run(outside, game, true, result) &&
          failure == "Patching, efgamex86.dll.rpatch: The patch changes 0x00ffffff, outside the program's memory");
    // Each of single player's hosts patches its DLL as it loads it, before
    // looking into it: one not made for it fails there.
    SearchSet files;
    CvarStore cvars;
    const std::vector<uint8_t> otherDll(expansion.begin(), expansion.end());
    const std::string refusal = "Patching, efgamex86.dll.rpatch: The patch was made for another version of the program";
    eliteforce::SpGameHost gameHost(files, cvars);
    gameHost.patches = patches;
    const Error gameLoad = gameHost.load(otherDll);
    CHECK(gameLoad && gameLoad.message == refusal);
    eliteforce::SpUiHost menus(files, cvars);
    menus.patches = patches;
    menus.patches[0].program = "efuix86.dll";
    const Error menusLoad = menus.load(otherDll);
    CHECK(menusLoad && menusLoad.message == refusal);
    // The image's last byte, and past it.
    outside[0].patch.edits[0].address = 0x1001fff;
    outside[0].patch.edits[0].before = {0};
    outside[0].patch.edits[0].after = {0};
    CHECK(run(outside, game, true, result) && result == 1);
    outside[0].patch.edits[0].before = {0, 0};
    outside[0].patch.edits[0].after = {0, 0};
    CHECK(!run(outside, game, true, result));
}

const std::string kScript = R"(-- reluva-script 1
-- level settings
local grip = reluva.option{id = "grip", kind = "number", default = 1, min = 1, max = 3}
function check()
    if reluva.stored("stop") then return "stopped by its data" end
end
function build()
    if reluva.read("scripts/base.txt") == "fail" then error("asked to fail") end
    reluva.write("scripts/loose.txt", reluva.read("scripts/loose.txt") .. " grip " .. grip)
    reluva.write("scripted.txt", reluva.read("asset") .. (reluva.exists("shadowed.txt") and " sees above" or ""))
    reluva.write("shadowed.txt", "script")
    reluva.write("seen.txt", reluva.read("chosen.txt"))
    reluva.write("chosen.txt", "script")
    reluva.write("listed.txt", table.concat(reluva.list("scripts/"), ","))
    reluva.write("own.txt", "script")
    if reluva.level == "settings" then
        reluva.store("runs", tostring(tonumber(reluva.stored("runs") or "0") + 1))
    end
    print("built at " .. reluva.level)
    reluva.write("downloads.txt", tostring(reluva.exists("downloaded.txt")))
end
)";

// A mod's script (P7.2c) at a start: it reads the game's files as they
// are under its mod, the paks' members included, and what it writes is
// played just above its mod's own files.
void testScripts(const std::filesystem::path &tmp) {
    // What a script may never give the game: code, paks, and names Windows can't keep.
    const auto writable = scriptLimits().writable;
    CHECK(writable("scripts/a.shader") && writable("autoexec.cfg") && writable(std::string(200, 'a')));
    for (const std::string &name : std::vector<std::string>{
             "vm/qagame.qvm", "vm/UI.QVM", "zz.pk3", "efgamex86.dll", "stvoy.exe", "efgamex86.dll.rpatch", "x.lua",
             std::string(201, 'a'), std::string("a<b"), std::string("x.")})
        CHECK(!writable(name));
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    writeFile(fixture.mods / "scripted" / "reluva.mod.ini", "[mod]\nschema=1\nname=Scripted\nversion=1\n");
    writeFile(fixture.mods / "scripted" / "reluva.mod.lua", kScript);
    writeFile(fixture.mods / "above" / "reluva.mod.ini", "[mod]\nschema=1\nname=Above\n");
    writeFile(fixture.mods / "above" / "shadowed.txt", "above");
    // The player takes chosen.txt from Beta, under the script's mod: the script's own goes too.
    writeFile(fixture.mods / "beta" / "chosen.txt", "beta");
    writeFile(fixture.mods / "scripted" / "chosen.txt", "scripted");
    // Its own file, over which what it writes is played.
    writeFile(fixture.mods / "scripted" / "own.txt", "mod");
    std::string scripted;
    std::string above;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "scripted", scripted)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, scripted, true)));
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "above", above)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, above, true)));
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "chosen.txt", fixture.beta)));
    // The fs_game mod played, whose downloads in the save folder are above every mod.
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    const MetaEngine *meta = findEngine("idtech3");
    CHECK(meta && meta->contentScriptLimits());
    if (!meta)
        return;
    GameTarget target;
    target.engineId = "idtech3";
    target.gameId = "stvef";
    target.description = "Elite Force";
    target.target = fixture.target;
    target.path = fixture.game;

    // A start, its script allowed `level`; the files played, or why it fails.
    const auto started = [&](ContentScriptLevel level, SearchSet &set, std::string &failure,
                             std::filesystem::path *saves = nullptr) {
        ContentStart start;
        CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kCode);
        if (start.step() != ContentStart::Step::kCode)
            return false;
        const auto &items = start.code()->items();
        CHECK(items.size() == 1 && start.code()->refused().empty());
        if (items.size() == 1)
            CHECK(items[0].mod == "Scripted" && items[0].name == "reluva.mod.lua" &&
                  items[0].wants == ContentScriptLevel::kSettings && items[0].digest == sha256(kScript));
        start.allowScript(0, level);
        CHECK(start.runCode(true) == ContentStart::Step::kLaunch);
        const auto launched = start.take();
        if (!launched || !launched->content)
            return false;
        if (saves)
            *saves = launched->savePath;
        writeFile(launched->savePath / "campaign" / "downloaded.txt", "downloaded");
        // As the engine's run starts it (P8.4a).
        ContentGameStart content;
        std::vector<std::string> printed;
        std::vector<std::string> warnings;
        const GameInfo *info = findGame("stvef");
        Error e = info ? startContent(*launched, *info, content, printed) : Error::fail("No Elite Force");
        if (!e) {
            CHECK(content.mod == "campaign");
            e = mountStarted(set, *launched, *info, content, content.mod, warnings);
        }
        failure = e.message;
        // So a failure that wasn't expected says why.
        if (e)
            std::printf("  the start failed: %s\n", failure.c_str());
        std::vector<std::string> said;
        if (level != ContentScriptLevel::kNone)
            said.push_back(std::string("Scripted: built at ") +
                           (level == ContentScriptLevel::kSettings ? "settings" : "content"));
        CHECK(e || printed == said);
        return !e;
    };
    SearchSet set;
    std::string failure;
    std::filesystem::path saves;
    CHECK(started(ContentScriptLevel::kSettings, set, failure, &saves));
    // Without a profile's folder, the script's data would be written beside the tests.
    if (saves.empty())
        return;
    const auto data = contentScriptDataPath(saves, scripted);
    ContentScriptData kept;
    CHECK(succeeded(loadContentScriptData(data, 4096, kept)));
    CHECK((kept.stored == std::map<std::string, std::string>{{"runs", "1"}}));
    // alpha's pak's member read, over the game's loose file.
    CHECK(readFile(set, "scripts/loose.txt") == "alpha pak grip 1");
    CHECK(readFile(set, "scripted.txt") == "beta" && readFile(set, "shadowed.txt") == "above");
    CHECK(readFile(set, "chosen.txt") == "beta" && readFile(set, "seen.txt") == "beta");
    CHECK(readFile(set, "listed.txt") == "base.txt,loose.txt");
    CHECK(readFile(set, "own.txt") == "script");
    CHECK(readFile(set, "downloads.txt") == "false" && readFile(set, "downloaded.txt") == "downloaded");

    // The player's settings, and the script's data, are the profile's.
    CHECK(succeeded(saveContentScriptData(data, {{{"grip", "2.5"}}, kept.stored})));
    CHECK(started(ContentScriptLevel::kSettings, set, failure));
    CHECK(succeeded(loadContentScriptData(data, 4096, kept)) && kept.stored.at("runs") == "2");
    CHECK(readFile(set, "scripts/loose.txt") == "alpha pak grip 2.5");
    // Files only: its defaults, and its data untouched.
    CHECK(started(ContentScriptLevel::kContent, set, failure));
    CHECK(succeeded(loadContentScriptData(data, 4096, kept)) && kept.stored.at("runs") == "2");
    CHECK(readFile(set, "scripts/loose.txt") == "alpha pak grip 1");
    // Not allowed: as if it had none.
    CHECK(started(ContentScriptLevel::kNone, set, failure));
    CHECK(readFile(set, "scripts/loose.txt") == "alpha pak" && !set.has("scripted.txt"));

    // Its check() stops the start, and so does its error.
    CHECK(succeeded(saveContentScriptData(data, {{}, {{"stop", "1"}}})));
    CHECK(!started(ContentScriptLevel::kSettings, set, failure) && failure == "Scripted: stopped by its data");
    CHECK(started(ContentScriptLevel::kContent, set, failure));
    writePak(fixture.game / "baseEF" / "pak0.pk3", "scripts/base.txt", "fail");
    CHECK(!started(ContentScriptLevel::kContent, set, failure) &&
          failure == "Scripted's script: reluva.mod.lua:8: asked to fail");
}

// What the started game compares in network play (P8.4b): its profile's
// files, else the release's and the mod played, whose folder is in the
// install.
void testStartedFingerprint(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    const GameInfo *info = findGame("stvef");
    CHECK(info != nullptr);
    if (!info)
        return;
    GameTarget target;
    target.engineId = "idtech3";
    target.gameId = "stvef";
    target.path = fixture.game;
    ContentGameStart start;
    std::vector<std::string> printed;
    CHECK(succeeded(startContent(target, *info, start, printed)));
    ContentFingerprint release;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", {}, {}, release)));
    const std::string plain = startedFingerprint(target, start, "");
    CHECK(plain == release.digest && plain.size() == 64);
    const std::string modded = startedFingerprint(target, start, "othermod");
    CHECK(modded.size() == 64 && modded != plain);
    CHECK(startedFingerprint(target, start, "missing") == plain);

    target.content = fixture.start();
    CHECK(target.content && succeeded(startContent(target, *info, start, printed)));
    ContentFingerprint profile;
    CHECK(target.content && succeeded(fingerprintContentSession(*target.content, profile)));
    CHECK(startedFingerprint(target, start, "othermod") == profile.digest && profile.digest != modded);
}

// A game folder's paks, its loose files and a script's files each have a
// rank in the folder's span: 997 paks fit, 998 don't.
void testPakSpan(const std::filesystem::path &tmp) {
    const auto dir = tmp / "many";
    for (int i = 0; i < 997; ++i) {
        char name[16];
        std::snprintf(name, sizeof name, "p%03d.pk3", i);
        writePak(dir / name, "scripts/many.txt", name);
    }
    std::vector<std::string> warnings;
    std::vector<ContentLayerArchive> out;
    CHECK(succeeded(openGameFolder(dir, true, warnings, {}, out)) && out.size() == 998 &&
          out.back().rank == kPrioritiesPerGameDir - 2 && out[996].rank == 997);
    writePak(dir / "zzz.pk3", "scripts/many.txt", "last");
    out.clear();
    const Error e = openGameFolder(dir, true, warnings, {}, out);
    CHECK(e && e.message.find("Too many .pk3 files") != std::string::npos);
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
    for (const char *file : {"maps/dm.bsp", "levelshots/dm.jpg", "real_scripts/x.txt"}) {
        check = checkContentLayout(*layout, {std::string("Mod/") + file});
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

// A profile's language: its pack's text over what the start mounts
// (mountStarted), and the game's own without one.
void testSessionTranslation(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    writeFile(fixture.game / "baseEF" / "ext_data" / "mp_itemnames.dat", "WEAPON_TEST \"Test phaser\"\n");
    const std::filesystem::path pack = fixture.mods / "French";
    writeFile(pack / "reluva.mod.ini", "[mod]\nschema=1\nname=French\ntype=translation\n[compatibility]\n"
                                       "engine=idtech3\ngame=stvef\n[translation]\nlanguage=fr\n");
    writeFile(pack / "mp_itemnames.tsv", "file\tkey\tcolumn\tenglish\ttranslation\n"
                                         "ext_data/mp_itemnames.dat\tWEAPON_TEST\t\tTest phaser\tTest phaseur\n");
    std::string french;
    CHECK(succeeded(fixture.manager.addModFolder(pack, french)));
    const GameInfo *info = findGame("stvef");
    CHECK(info != nullptr);
    if (!info)
        return;
    const auto mounted = [&](bool translated, SearchSet &set) {
        CHECK(succeeded(fixture.manager.setTranslation(fixture.profile, translated ? french : "")));
        const auto session = fixture.start({true, true, true});
        if (!session)
            return;
        CHECK((session->translation() != nullptr) == translated);
        ContentGameStart start;
        CHECK(succeeded(start.content.bind(session, nativeModNamer("baseEF"))));
        GameTarget target;
        target.gameId = "stvef";
        target.path = fixture.game;
        target.savePath = tmp / "home";
        std::vector<std::string> warnings;
        CHECK(succeeded(mountStarted(set, target, *info, start, "", warnings)));
    };
    SearchSet set;
    mounted(true, set);
    CHECK(readFile(set, "ext_data/mp_itemnames.dat") == "WEAPON_TEST \"Test phaseur\"\n");
    CHECK(readFile(set, "scripts/loose.txt") == "alpha pak");
    SearchSet plain;
    mounted(false, plain);
    CHECK(readFile(plain, "ext_data/mp_itemnames.dat") == "WEAPON_TEST \"Test phaser\"\n");
    CHECK(plain.size() + 1 == set.size());
}

} // namespace

static const reluva::test::Suite kSuite("idtech3.unit.content",
                                        {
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
                                            {"single player's patches", testSinglePlayerPatches},
                                            {"scripts", testScripts},
                                            {"pak span", testPakSpan},
                                            {"started fingerprint", testStartedFingerprint},
                                            {"session translation", testSessionTranslation},
                                        });
