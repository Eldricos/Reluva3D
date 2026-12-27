// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Angel Game Engine's content adapter: Midtown Madness 2's files
// under a mod profile's launch session, and the adapter obligations.

#include "engines/age/filesystem.h"
#include "engines/age/formats/race.h"
#include "engines/age/formats/replay.h"
#include "engines/age/game/options.h"
#include "engines/age/game/record.h"
#include "engines/age/games.h"
#include "engines/content_start.h"
#include "engines/registry.h"

#include "tests/engines/age/support.h"
#include "tests/support/content_acceptance.h"
#include "tests/support/content_fixture.h"

#include "common/content_script.h"
#include "common/sha256.h"

#include <cstdio>

using namespace reluva;
using namespace reluva::age;
using namespace reluva::age::test_support;
using namespace reluva::test;

namespace {

void writeAr(const std::filesystem::path &path, const std::vector<ArFile> &files) {
    const auto bytes = buildAr(files);
    writeFile(path, std::string(bytes.begin(), bytes.end()));
}

std::string fileText(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

GameTarget makeTarget(const ContentFixture &fixture) {
    GameTarget target;
    target.engineId = "age";
    target.gameId = "mm2";
    target.description = "Midtown Madness 2";
    target.target = fixture.target;
    target.path = fixture.game;
    return target;
}

// The fixture's game as a Midtown Madness 2 install, and its mods as the
// game's own add-ons: alpha an archive of its own beside a loose file.
void makeInstall(const ContentFixture &fixture) {
    writeAr(fixture.game / "mm2core.ar", {{"tune/a.txt", toBytes("core"), {}}, {"tune/b.txt", toBytes("core"), {}}});
    // Ranked above mm2core.ar, as its name sorts after it.
    writeAr(fixture.game / "mm2tex.ar", {{"texture/sky.tex", toBytes("sky"), {}}, {"tune/a.txt", toBytes("tex"), {}}});
    writeAr(fixture.mods / "alpha" / "alpha.ar",
            {{"tune/a.txt", toBytes("alpha archive"), {}}, {"asset", toBytes("alpha archive"), {}}});
    writeAr(fixture.mods / "unused" / "unused.ar", {{"tune/unused.txt", toBytes("MARKER"), {}}});
}

void testSessionMount(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp, "age", "mm2", "Midtown Madness 2");
    makeInstall(fixture);
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    std::vector<std::string> warnings;
    SearchSet set;
    CHECK(succeeded(mountContentGame(set, fixture.game, *session, warnings)) && warnings.empty());
    // alpha's archive over the install's, its loose files over its archive,
    // and beta (enabled last) over alpha.
    CHECK(readFile(set, "tune/a.txt") == "alpha archive" && readFile(set, "tune/b.txt") == "core");
    CHECK(readFile(set, "asset") == "beta" && readFile(set, "maps/alpha.map") == "alpha");
    CHECK(readFile(set, "texture/sky.tex") == "sky");
    CHECK(!set.has("reluva.mod.ini") && !set.has("tune/unused.txt") && !set.has("secret"));

    // An install without its archives fails, and leaves the set as it was.
    CHECK(mountContentGame(set, tmp / "none", *session, warnings));
    CHECK(readFile(set, "tune/a.txt") == "alpha archive");
    // A damaged archive of a mod's is left out, and said.
    writeFile(fixture.mods / "alpha" / "broken.ar", "not an archive");
    CHECK(succeeded(mountContentGame(set, fixture.game, *session, warnings)) && warnings.size() == 1);
}

// Per-resource choices (P6.1), inside the archives the game reads: a
// member of alpha's archive chosen over beta, the install's over alpha's.
void testResourceChoices(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp, "age", "mm2", "Midtown Madness 2");
    makeInstall(fixture);
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "asset", fixture.alpha)));
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "tune/a.txt", "")));
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "texture/sky.tex", fixture.beta)));
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    std::vector<std::string> warnings;
    SearchSet set;
    CHECK(succeeded(mountContentGame(set, fixture.game, *session, warnings)));
    // alpha's loose asset over its archive's still, as the game reads a
    // folder; and the release's tune over alpha's, mm2tex.ar's over mm2core.ar's.
    CHECK(readFile(set, "asset") == "alpha" && readFile(set, "tune/a.txt") == "tex");
    // beta hasn't got sky.tex: the install's stays, and that is told.
    CHECK(readFile(set, "texture/sky.tex") == "sky" && warnings.size() == 1);
}

// The game has no mods of its own to switch between: a native mod can't
// be chosen, and one that got into a session isn't mounted.
void testNativeRefused(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp, "age", "mm2", "Midtown Madness 2");
    makeInstall(fixture);
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    CHECK(!fixture.start({true, false}));
    const auto session = fixture.start({true, true});
    if (!session)
        return;
    std::vector<std::string> warnings;
    SearchSet set;
    CHECK(mountContentGame(set, fixture.game, *session, warnings));
}

void testObligations(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp, "age", "mm2", "Midtown Madness 2");
    makeInstall(fixture);
    writeFile(fixture.mods / "Story" / "story.txt", "MARKER");
    const auto sources = snapshotFiles({fixture.game, fixture.mods});
    std::vector<std::string> warnings;

    // An empty profile plays what no profile does.
    SearchSet vanilla;
    CHECK(succeeded(mountGame(vanilla, fixture.game, warnings)));
    std::string empty;
    CHECK(succeeded(fixture.manager.createProfile("Empty", empty)));
    CHECK(succeeded(fixture.manager.select(empty)));
    SearchSet none;
    if (const auto session = fixture.start({true, false}))
        CHECK(succeeded(mountContentGame(none, fixture.game, *session, warnings)));
    else
        fail("no session for an empty profile");
    expectNone(checkSameFiles(vanilla, none), "same as without RMS");

    CHECK(succeeded(fixture.manager.select(fixture.profile)));
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    SearchSet set;
    CHECK(succeeded(mountContentGame(set, fixture.game, *session, warnings)));
    expectNone(checkCoherentEnumeration(set), "coherent enumeration");
    expectNone(checkMarkerAbsent(set, "MARKER"), "disabled content absent");
    // The game runs no code from its files, so there is none to review.
    expectNone(
        checkCodeOrigins(set, [](const std::string &name) { return name.ends_with(".dll") || name.ends_with(".exe"); },
                         {fixture.game}),
        "no mod code");

    // Its writes: the profile's options, started from the game's.
    const auto games = tmp / "games";
    writeFile(games / "Midtown Madness 2" / GameOptions::kFileName, "game options");
    const auto saves = snapshotFiles({fixture.game, fixture.mods, games});
    GameTarget target;
    target.target = "Midtown Madness 2";
    target.content = session;
    setSavePaths(target, games);
    startOptionsFrom(target.savePath, target.gameSavePath);
    CHECK(fileText(target.savePath / GameOptions::kFileName) == "game options");
    expectNone(checkChangesWithin(saves, snapshotFiles({fixture.game, fixture.mods, games}), {target.savePath}),
               "writes contained");
    // Its own, once it has them, are kept.
    writeFile(target.savePath / GameOptions::kFileName, "profile options");
    startOptionsFrom(target.savePath, target.gameSavePath);
    CHECK(fileText(target.savePath / GameOptions::kFileName) == "profile options");
    startOptionsFrom(target.gameSavePath, target.gameSavePath);
    CHECK(fileText(target.gameSavePath / GameOptions::kFileName) == "game options");
    // Without either folder, nothing: not a file in the working folder.
    const auto working = std::filesystem::current_path();
    std::filesystem::create_directories(tmp / "working");
    std::filesystem::current_path(tmp / "working");
    startOptionsFrom({}, target.gameSavePath);
    CHECK(!std::filesystem::exists(tmp / "working" / GameOptions::kFileName));
    writeFile(tmp / "working" / GameOptions::kFileName, "working folder");
    startOptionsFrom(tmp / "fresh", {});
    std::filesystem::current_path(working);
    CHECK(fileText(tmp / "working" / GameOptions::kFileName) == "working folder" &&
          !std::filesystem::exists(tmp / "fresh"));
    expectNone(checkUnchanged(sources, snapshotFiles({fixture.game, fixture.mods})), "sources unchanged");
}

// Everything the game writes as it's played (options, drivers, records,
// replays saved, renamed and deleted) goes to the profile's own folder.
void testGameWrites(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp, "age", "mm2", "Midtown Madness 2");
    makeInstall(fixture);
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    const auto games = tmp / "games";
    GameTarget target = makeTarget(fixture);
    target.content = session;
    setSavePaths(target, games);
    writeFile(target.gameSavePath / GameOptions::kFileName, "game options");
    const auto before = snapshotFiles({tmp});

    startOptionsFrom(target.savePath, target.gameSavePath);
    GameOptions options = loadOptions(target.savePath);
    CHECK(!options.save(target.savePath));
    DriverRoster roster;
    CHECK(!roster.load(target.savePath));
    CHECK(!roster.add("Ace", true) && !roster.save());
    PlayerRecord record;
    CHECK(!record.load(target.savePath, roster.driver().file));
    record.raced("sf", RaceKind::kBlitz, 0, true, 1, 60);
    CHECK(!record.save());
    Replay replay;
    replay.name = "First";
    replay.city = "sf";
    CHECK(!saveReplay(target.savePath, replay));
    replay.name = "Second";
    CHECK(!saveReplay(target.savePath, replay));
    auto replays = listReplays(target.savePath);
    CHECK(replays.size() == 2);
    if (replays.size() == 2) {
        CHECK(!renameReplay(target.savePath, replays[0], "Renamed"));
        CHECK(!deleteReplay(replays[1]));
    }
    CHECK(listReplays(target.savePath).size() == 1);
    CHECK(listReplays(target.gameSavePath).empty());

    const auto after = snapshotFiles({tmp});
    expectNone(checkChangesWithin(before, after, {target.savePath}), "writes contained");
    CHECK(after.size() > before.size());
}

// The launcher's start: no code to ask about, so straight to the launch.
void testContentStart(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp, "age", "mm2", "Midtown Madness 2");
    makeInstall(fixture);
    const MetaEngine *meta = findEngine("age");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    CHECK((meta->contentSupport() == ContentSupport{true, false, true}));
    ContentStart start;
    CHECK(start.begin(fixture.manager, *meta, makeTarget(fixture), tmp / "games") == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    CHECK(launched && launched->content && launched->content->plan().mountedMods().size() == 2);
    CHECK(launched && launched->savePath == tmp / "games" / "Midtown Madness 2" / "profiles" / fixture.profile);
    if (!launched || !launched->content)
        return;

    // What the engine's start gives the game: the profile's files, and its
    // options started from the game's.
    writeFile(launched->gameSavePath / GameOptions::kFileName, "game options");
    SearchSet set;
    std::vector<std::string> warnings;
    std::vector<std::string> printed;
    CHECK(succeeded(startContent(*launched, set, warnings, printed)) && warnings.empty() && printed.empty());
    CHECK(readFile(set, "tune/a.txt") == "alpha archive" && readFile(set, "asset") == "beta");
    CHECK(!set.has("tune/unused.txt"));
    CHECK(fileText(launched->savePath / GameOptions::kFileName) == "game options");
    // A failed start leaves the files as they were.
    GameTarget broken = *launched;
    broken.path = tmp / "none";
    CHECK(startContent(broken, set, warnings, printed));
    CHECK(readFile(set, "asset") == "beta");
    // Without a profile, the install as it is, and its options its own.
    GameTarget plain = makeTarget(fixture);
    setSavePaths(plain, tmp / "games");
    CHECK(succeeded(startContent(plain, set, warnings, printed)));
    CHECK(readFile(set, "tune/a.txt") == "tex" && readFile(set, "asset") == "base");
    CHECK(fileText(plain.savePath / GameOptions::kFileName) == "game options");
}

// Safe mode (P6.2): asked for, or offered after the profile's last start
// went wrong; the game as it is without a profile, the profile untouched.
void testSafeMode(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp, "age", "mm2", "Midtown Madness 2");
    makeInstall(fixture);
    const MetaEngine *meta = findEngine("age");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    const ContentStorageRoots roots{fixture.data, fixture.data, fixture.data, fixture.data};
    const auto saved = *fixture.manager.findProfile(fixture.profile);
    ContentStart start;
    CHECK(start.begin(fixture.manager, *meta, makeTarget(fixture), tmp / "games") == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    if (!launched || !launched->content)
        return;
    const ContentReviewScope scope = launched->content->scope();

    // Asked for: no session, so main gives it the game's own save folder.
    CHECK(start.beginSafe(fixture.manager, *meta, makeTarget(fixture), tmp / "games") == ContentStart::Step::kLaunch);
    const auto safe = start.take();
    CHECK(safe && !safe->content && safe->official.empty());

    // A start that never ended: the next start with the profile asks.
    CHECK(succeeded(beginContentLaunch(roots, scope.targetId, scope.profileId)));
    CHECK(succeeded(fixture.manager.refresh()));
    CHECK(fixture.manager.lastLaunch() && !fixture.manager.lastLaunch()->ended);
    CHECK(start.begin(fixture.manager, *meta, makeTarget(fixture), tmp / "games") == ContentStart::Step::kRecover);
    CHECK(start.lastLaunch() && start.review() && start.review()->profile.profileId == fixture.profile);
    CHECK(!start.take());
    CHECK(start.safe() == ContentStart::Step::kLaunch);
    const auto recovered = start.take();
    CHECK(recovered && !recovered->content);
    // Safe mode doesn't forget it: the mods are still to be tried again.
    CHECK(succeeded(fixture.manager.refresh()) && fixture.manager.lastLaunch());

    // One that ended in an error, said on one line; starting with the mods
    // again forgets it.
    CHECK(succeeded(endContentLaunch(roots, scope.targetId, Error::fail("bad\nfile"))));
    CHECK(succeeded(fixture.manager.refresh()));
    CHECK((fixture.manager.lastLaunch() == ContentLaunchRecord{scope.profileId, true, "bad file"}));
    CHECK(start.begin(fixture.manager, *meta, makeTarget(fixture), tmp / "games") == ContentStart::Step::kRecover);
    CHECK(start.lastLaunch() && start.lastLaunch()->ended);
    CHECK(start.retry() == ContentStart::Step::kLaunch);
    const auto again = start.take();
    CHECK(again && again->content);
    CHECK(!fixture.manager.lastLaunch());
    std::optional<ContentLaunchRecord> record;
    CHECK(succeeded(readContentLaunch(roots, scope.targetId, record)) && !record);
    // Cancelling leaves it remembered.
    CHECK(succeeded(beginContentLaunch(roots, scope.targetId, scope.profileId)));
    CHECK(succeeded(fixture.manager.refresh()));
    CHECK(start.begin(fixture.manager, *meta, makeTarget(fixture), tmp / "games") == ContentStart::Step::kRecover);
    start.cancel();
    CHECK(succeeded(fixture.manager.refresh()) && fixture.manager.lastLaunch());

    // A start that ended well is forgotten; another profile's isn't asked about.
    CHECK(succeeded(endContentLaunch(roots, scope.targetId, Error::success())));
    CHECK(succeeded(readContentLaunch(roots, scope.targetId, record)) && !record);
    CHECK(succeeded(endContentLaunch(roots, scope.targetId, Error::fail("nothing to end"))));
    CHECK(succeeded(readContentLaunch(roots, scope.targetId, record)) && !record);
    std::string other;
    CHECK(succeeded(fixture.manager.createProfile("Other", other)));
    CHECK(succeeded(beginContentLaunch(roots, scope.targetId, other)));
    CHECK(succeeded(fixture.manager.select(fixture.profile)));
    CHECK(start.begin(fixture.manager, *meta, makeTarget(fixture), tmp / "games") == ContentStart::Step::kLaunch);

    // A damaged record only advised: it is left out.
    ContentManagementPaths paths;
    CHECK(succeeded(contentManagementPaths(roots, paths)));
    const auto file = paths.launches / ("target-" + scope.targetId + ".ini");
    writeFile(file, "[launch]\nschema=1\nstate=running\n");
    CHECK(readContentLaunch(roots, scope.targetId, record));
    writeFile(file, "[launch]\nschema=1\nprofile=" + scope.profileId + "\nstate=lost\n");
    CHECK(readContentLaunch(roots, scope.targetId, record));
    CHECK(succeeded(fixture.manager.refresh()) && !fixture.manager.lastLaunch());
    CHECK(start.begin(fixture.manager, *meta, makeTarget(fixture), tmp / "games") == ContentStart::Step::kLaunch);
    CHECK(beginContentLaunch(roots, "not an id", scope.profileId) && beginContentLaunch(roots, scope.targetId, ""));

    // The profile is as it was, and still selected.
    CHECK(succeeded(fixture.manager.refresh()));
    const auto *after = fixture.manager.findProfile(fixture.profile);
    CHECK(after && after->revision == saved.revision && after->choices == saved.choices);
    CHECK(fixture.manager.selection().profile.profileId == fixture.profile);
}

// Archives a player dropped into the install: left out under a profile
// until they're taken as mods, then played as they were.
void testAddOns(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp, "age", "mm2", "Midtown Madness 2");
    makeInstall(fixture);
    // One ranked under the game's own archives, by name, one over them.
    writeAr(fixture.game / "AA-Old.ar", {{"tune/old.txt", toBytes("ADDON old"), {}}});
    writeAr(fixture.game / "zz-car.ar",
            {{"tune/a.txt", toBytes("ADDON car"), {}}, {"vehicle/car.txt", toBytes("ADDON car"), {}}});
    const MetaEngine *meta = findEngine("age");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    const GameTarget target = makeTarget(fixture);
    const std::vector<ContentAddOn> found = meta->addOnsIn(target);
    CHECK((found == std::vector<ContentAddOn>{{"AA-Old.ar", {fixture.game / "AA-Old.ar"}},
                                              {"zz-car.ar", {fixture.game / "zz-car.ar"}}}));
    CHECK(ownArchive("MM2Core.AR") && ownArchive("mm2audex.ar") && !ownArchive("mm2core.ar.bak") &&
          !ownArchive("zz-car.ar"));

    // Without a profile, the game reads them.
    std::vector<std::string> warnings;
    SearchSet vanilla;
    CHECK(succeeded(mountGame(vanilla, fixture.game, warnings)));
    CHECK(readFile(vanilla, "tune/a.txt") == "ADDON car" && readFile(vanilla, "tune/old.txt") == "ADDON old");
    // A profile made before they're taken, so it gets them.
    std::string plain;
    CHECK(succeeded(fixture.manager.createProfile("Plain", plain)));

    // Under a profile, nothing of theirs, not even the archives as files.
    const auto sources = snapshotFiles({fixture.game, fixture.mods});
    ContentStart start;
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kWarnings);
    CHECK((start.addOns() == std::vector<std::string>{"AA-Old.ar", "zz-car.ar"}));
    CHECK(start.acceptWarnings() == ContentStart::Step::kLaunch);
    const auto left = start.take();
    if (!left || !left->content)
        return;
    SearchSet set;
    CHECK(succeeded(mountContentGame(set, fixture.game, *left->content, warnings)));
    expectNone(checkMarkerAbsent(set, "ADDON"), "add-ons absent");
    expectNone(checkCoherentEnumeration(set), "coherent enumeration");
    CHECK(readFile(set, "tune/a.txt") == "alpha archive" && readFile(set, "tune/b.txt") == "core");

    // Taken, the install is left as it was and the start asks nothing.
    CHECK(succeeded(fixture.manager.takeAddOns(found)));
    expectNone(checkUnchanged(sources, snapshotFiles({fixture.game, fixture.mods})), "sources unchanged");
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kLaunch);
    const auto taken = start.take();
    if (!taken || !taken->content)
        return;
    CHECK(succeeded(mountContentGame(set, fixture.game, *taken->content, warnings)));
    // Under the profile's own mods.
    CHECK(readFile(set, "tune/a.txt") == "alpha archive" && readFile(set, "vehicle/car.txt") == "ADDON car");
    CHECK(readFile(set, "tune/old.txt") == "ADDON old");

    // A profile with only them plays what the game did without one.
    CHECK(succeeded(fixture.manager.select(plain)));
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    SearchSet same;
    CHECK(succeeded(mountContentGame(same, fixture.game, *session, warnings)));
    expectNone(checkSameFiles(vanilla, same), "same as without RMS");
}

// A package checked against Midtown Madness 2's layout (P6.9d): its
// archives at the game's top, loose files under the archives' folders.
void testLayout(const std::filesystem::path &tmp) {
    const MetaEngine *age = findEngine("age");
    CHECK(age != nullptr);
    if (!age)
        return;
    ContentFixture fixture(tmp);
    GameTarget target = makeTarget(fixture);
    const auto layout = age->contentLayout(target);
    CHECK(layout.has_value());
    if (!layout)
        return;
    auto check = checkContentLayout(*layout, {"vpmine.ar", "readme.txt"});
    CHECK(check.verdict == ContentLayoutVerdict::kAsIs);
    check = checkContentLayout(*layout, {"Mine/tune/vpmine.info", "Mine/geometry/vpmine_body.pkg",
                                         "Mine/texture/vpmine.tex", "Mine/bound/vpmine_bound.bnd"});
    CHECK(check.verdict == ContentLayoutVerdict::kAsIs && check.groups.size() == 1 && check.groups[0].root == "Mine");
    CHECK(checkContentLayout(*layout, {"Mine/vehicles/x.dat"}).verdict == ContentLayoutVerdict::kManual);
    target.gameId = "other";
    CHECK(!age->contentLayout(target));
}

// The files Midtown Madness 2 ships with, which a captured install's
// copies of are left to the release (P6.9g); it keeps none of the player's.
void testOfficialFiles(const std::filesystem::path &) {
    const MetaEngine *age = findEngine("age");
    CHECK(age != nullptr);
    if (!age)
        return;
    const auto files = age->officialFiles("mm2");
    CHECK(files.size() == 5);
    for (const FileSignature &file : files)
        CHECK(file.md5.size() == 32 && file.size > 0);
    // Detection's signature among them.
    const FileSignature &core = detectionTable().front().files.front();
    CHECK(std::any_of(files.begin(), files.end(), [&](const FileSignature &f) {
        return f.name == core.name && f.md5 == core.md5 && f.size == core.size;
    }));
    CHECK(age->officialFiles("other").empty());
    CHECK(age->secretFiles("mm2").empty());
}

std::string sha256(const std::string &bytes) {
    Sha256 hash;
    hash.update(bytes.data(), bytes.size());
    return hash.hexDigest();
}

const std::string kScript = R"(-- reluva-script 1
-- level settings
local grip = reluva.option{id = "grip", kind = "number", default = 1, min = 1, max = 3}
function check()
    if reluva.stored("stop") then return "stopped by its data" end
end
function build()
    if reluva.read("only-base") == "fail" then error("asked to fail") end
    reluva.write("tune/a.txt", reluva.read("tune/a.txt") .. " grip " .. grip)
    reluva.write("scripted.txt", reluva.read("asset") .. (reluva.exists("shadowed.txt") and " sees above" or ""))
    reluva.write("shadowed.txt", "script")
    reluva.write("seen.txt", reluva.read("chosen.txt"))
    reluva.write("chosen.txt", "script")
    reluva.write("listed.txt", table.concat(reluva.list("tune/"), ","))
    local top = {}
    for _, name in ipairs(reluva.list("")) do top[name] = true end
    reluva.write("top.txt", tostring(top["tune/"] and top["asset"] and not top["tune/a.txt"]))
    reluva.write("own.txt", "script")
    if reluva.level == "settings" then
        reluva.store("runs", tostring(tonumber(reluva.stored("runs") or "0") + 1))
    end
    print("built at " .. reluva.level)
end
)";

// A mod's script (P6.8) at a start: it reads the game's files as they are
// under its mod, the archives' members included, and what it writes is
// played just above its mod.
void testScripts(const std::filesystem::path &tmp) {
    // What a script may never give the game: code, and names Windows can't keep.
    const auto writable = scriptLimits().writable;
    CHECK(writable("tune/vpcar.info") && writable("new.ar") && writable(std::string(200, 'a')));
    for (const std::string &name : std::vector<std::string>{
             "midtown2.exe", "tune/a.dll", "midtown2.exe.rpatch", "x.lua", std::string(201, 'a'), std::string("a<b"),
             std::string("a?"), std::string("dir./x"), std::string("dir /x"), std::string("x."),
             std::string("a\x01"
                         "b")})
        CHECK(!writable(name));
    ContentFixture fixture(tmp, "age", "mm2", "Midtown Madness 2");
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
    const MetaEngine *meta = findEngine("age");
    CHECK(meta && meta->contentScriptLimits());
    if (!meta)
        return;

    // A start, its script allowed `level`; the files played, or why it fails.
    const auto started = [&](ContentScriptLevel level, SearchSet &set, std::string &failure,
                             std::filesystem::path *saves = nullptr) {
        ContentStart start;
        CHECK(start.begin(fixture.manager, *meta, makeTarget(fixture), tmp / "games") == ContentStart::Step::kCode);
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
        std::vector<std::string> printed;
        std::vector<std::string> warnings;
        const Error e = startContent(*launched, set, warnings, printed);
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
    // alpha's archive's member read, and its own over it.
    CHECK(readFile(set, "tune/a.txt") == "alpha archive grip 1");
    CHECK(readFile(set, "scripted.txt") == "beta" && readFile(set, "shadowed.txt") == "above");
    CHECK(readFile(set, "chosen.txt") == "beta" && readFile(set, "seen.txt") == "beta");
    CHECK(readFile(set, "listed.txt") == "a.txt,b.txt" && readFile(set, "top.txt") == "true");
    CHECK(readFile(set, "own.txt") == "script");

    // The player's settings, and the script's data, are the profile's.
    CHECK(succeeded(saveContentScriptData(data, {{{"grip", "2.5"}}, kept.stored})));
    CHECK(started(ContentScriptLevel::kSettings, set, failure));
    CHECK(succeeded(loadContentScriptData(data, 4096, kept)) && kept.stored.at("runs") == "2");
    CHECK(readFile(set, "tune/a.txt") == "alpha archive grip 2.5");
    // Files only: its defaults, and its data untouched.
    CHECK(started(ContentScriptLevel::kContent, set, failure));
    CHECK(succeeded(loadContentScriptData(data, 4096, kept)) && kept.stored.at("runs") == "2");
    CHECK(readFile(set, "tune/a.txt") == "alpha archive grip 1");
    // Not allowed: as if it had none.
    CHECK(started(ContentScriptLevel::kNone, set, failure));
    CHECK(readFile(set, "tune/a.txt") == "alpha archive" && !set.has("scripted.txt"));

    // Its check() stops the start, and so does its error.
    CHECK(succeeded(saveContentScriptData(data, {{}, {{"stop", "1"}}})));
    CHECK(!started(ContentScriptLevel::kSettings, set, failure) && failure == "Scripted: stopped by its data");
    CHECK(started(ContentScriptLevel::kContent, set, failure));
    writeFile(fixture.game / "only-base", "fail");
    CHECK(!started(ContentScriptLevel::kContent, set, failure) &&
          failure == "Scripted's script: reluva.mod.lua:8: asked to fail");
}

// A folder's archives, its loose files and a script's files each have a
// rank in the folder's span: 997 archives fit, 998 don't.
void testArchiveSpan(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp, "age", "mm2", "Midtown Madness 2");
    makeInstall(fixture);
    const auto many = fixture.mods / "alpha";
    for (int i = 0; i < 996; ++i) {
        char name[16];
        std::snprintf(name, sizeof name, "m%03d.ar", i);
        writeAr(many / name, {{"tune/many.txt", toBytes(name), {}}});
    }
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    std::vector<std::string> warnings;
    SearchSet set;
    // With alpha.ar, 997.
    CHECK(succeeded(mountContentGame(set, fixture.game, *session, warnings)));
    writeAr(many / "zzz.ar", {{"tune/many.txt", toBytes("last"), {}}});
    const Error e = mountContentGame(set, fixture.game, *session, warnings);
    CHECK(e && e.message.find("Too many .ar files") != std::string::npos);
}

} // namespace

static const reluva::test::Suite kSuite("age.unit.content", {
                                                                {"session mount", testSessionMount},
                                                                {"resource choices", testResourceChoices},
                                                                {"safe mode", testSafeMode},
                                                                {"native refused", testNativeRefused},
                                                                {"adapter obligations", testObligations},
                                                                {"content start", testContentStart},
                                                                {"add-ons", testAddOns},
                                                                {"game writes", testGameWrites},
                                                                {"layout", testLayout},
                                                                {"official files", testOfficialFiles},
                                                                {"scripts", testScripts},
                                                                {"archive span", testArchiveSpan},
                                                            });
