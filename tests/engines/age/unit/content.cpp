// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Angel Game Engine's content adapter: Midtown Madness 2's files
// under a mod profile's launch session, and the adapter obligations.

#include "engines/age/filesystem.h"
#include "engines/age/game/options.h"
#include "engines/content_start.h"
#include "engines/registry.h"

#include "tests/engines/age/support.h"
#include "tests/support/content_acceptance.h"
#include "tests/support/content_fixture.h"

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

// The launcher's start: no code to ask about, so straight to the launch.
void testContentStart(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp, "age", "mm2", "Midtown Madness 2");
    makeInstall(fixture);
    const MetaEngine *meta = findEngine("age");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    CHECK((meta->contentSupport() == ContentSupport{true, false}));
    GameTarget target;
    target.engineId = "age";
    target.gameId = "mm2";
    target.description = "Midtown Madness 2";
    target.target = fixture.target;
    target.path = fixture.game;
    ContentStart start;
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    CHECK(launched && launched->content && launched->content->plan().mountedMods().size() == 2);
    CHECK(launched && launched->savePath == tmp / "games" / "Midtown Madness 2" / "profiles" / fixture.profile);
}

} // namespace

static const reluva::test::Suite kSuite("age.unit.content", {
                                                                {"session mount", testSessionMount},
                                                                {"native refused", testNativeRefused},
                                                                {"adapter obligations", testObligations},
                                                                {"content start", testContentStart},
                                                            });
