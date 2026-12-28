// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_search.h"

#include "common/content_official.h"

#include "tests/support/content_fixture.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <system_error>

using namespace reluva;
using namespace reluva::test;

namespace {

void testLooseLayers(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    const auto session = fixture.start();
    if (!session)
        return;
    const auto layers = contentSearchLayers(*session);
    CHECK(layers.size() == 2);
    if (layers.size() == 2)
        CHECK(layers[0].id == "mod:" + fixture.alpha && layers[1].id == "mod:" + fixture.beta &&
              std::filesystem::equivalent(layers[1].folder, fixture.mods / "beta") && layers[1].mod &&
              layers[1].mod->name == "Beta");

    SearchSet set;
    fixture.base(set);
    CHECK(succeeded(mountContentSession(*session, set, 100, 10)));
    CHECK(set.size() == 3);
    CHECK(readFile(set, "asset") == "beta");
    CHECK(readFile(set, "only-base") == "base");
    CHECK(readFile(set, "maps/alpha.map") == "alpha");
    // Neither a manifest nor a mod that isn't enabled can be reached.
    CHECK(!set.has("reluva.mod.ini") && !set.has("secret"));
    const auto names = set.list();
    CHECK((names == std::vector<std::string>{"Asset", "maps/alpha.map", "only-base"}));

    // The mods' own files are left as they were.
    std::ifstream in(fixture.mods / "alpha" / "asset");
    std::string bytes;
    in >> bytes;
    CHECK(bytes == "alpha");
}

void testEngineOpeners(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    const auto session = fixture.start();
    if (!session)
        return;

    // A native mod needs its engine's opener; a failure adds nothing.
    SearchSet set;
    fixture.base(set);
    CHECK(mountContentSession(*session, set, 100, 10));
    CHECK(set.size() == 1 && readFile(set, "asset") == "base");

    // An engine applying its native mod another way leaves it out here, and
    // can rank several archives inside one layer.
    std::vector<std::string> seen;
    const auto engineOpener = [&](const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &out) {
        seen.push_back(layer.id);
        if (layer.kind == ContentKind::kNativeMod)
            return Error::success();
        if (Error e = openLooseContentLayer(layer, out))
            return e;
        auto again = std::make_unique<DirectoryArchive>();
        if (Error e = again->open(layer.folder))
            return e;
        out.push_back({std::move(again), 9});
        return Error::success();
    };
    CHECK(succeeded(mountContentSession(*session, set, 100, 10, engineOpener)));
    CHECK(seen.size() == 3 && set.size() == 5);
    CHECK(readFile(set, "asset") == "beta");
    const auto archives = set.archives();
    CHECK(archives.size() == 5 &&
          std::filesystem::equivalent(std::filesystem::path(archives[0]->describe()), fixture.mods / "beta"));

    // Out-of-range ranks, spans and priorities are refused whole.
    const auto outOfLayer = [](const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &out) {
        if (layer.kind == ContentKind::kNativeMod)
            return Error::success();
        if (Error e = openLooseContentLayer(layer, out))
            return e;
        out.back().rank = 10;
        return Error::success();
    };
    CHECK(mountContentSession(*session, set, 100, 10, outOfLayer));
    CHECK(mountContentSession(*session, set, 100, 0, engineOpener));
    const auto nothing = [](const ContentSearchLayer &, std::vector<ContentLayerArchive> &) {
        return Error::success();
    };
    CHECK(mountContentSession(*session, set, 100, 0, nothing));
    CHECK(mountContentSession(*session, set, std::numeric_limits<int>::max() - 5, 10, engineOpener));
    CHECK(set.size() == 5);
}

void testMovedFolder(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    const auto session = fixture.start();
    if (!session)
        return;
    // Gone after the session started: the start fails rather than playing
    // without it.
    std::filesystem::rename(fixture.mods / "beta", fixture.mods / "moved");
    SearchSet set;
    fixture.base(set);
    CHECK(mountContentSession(*session, set, 100, 10));
    CHECK(set.size() == 1);
}

// Elite Force with two official layers to release r2: "patch" and then
// "update", each with files of its own and changes to what is below it.
ContentGame officialGame(const std::filesystem::path &tmp) {
    writeFile(tmp / "patch" / "new.txt", "patch");
    writeFile(tmp / "patch" / "game.dll", "patch dll");
    writeFile(tmp / "update" / "update.txt", "update");
    writeFile(tmp / "update" / "New.txt", "update new");
    auto game = baseContentGame("idtech3", "stvef", "install", {true, true});
    game.graph.releases.push_back({"r1", {}, {}, {}});
    game.graph.releases.push_back({"r2", {}, {}, {}});
    OfficialContent patch;
    patch.id = "patch";
    patch.folder = tmp / "patch";
    patch.sourceRelease = std::string(kBaseContentRelease);
    patch.resultRelease = "r1";
    patch.deletions = {"old/", "only-base"};
    patch.renames = {
        {"swap1", "swap2"}, {"swap2", "swap1"}, {"readme.txt", "Docs/Readme.txt"}, {"ef.exe", "ef-1.1.exe"}};
    patch.executables = {{"sp", "ef-1.1.exe"}, {"mp", "GAME.DLL"}, {"swapped", "swap2"}};
    OfficialContent update;
    update.id = "update";
    update.folder = tmp / "update";
    update.sourceRelease = "r1";
    update.resultRelease = "r2";
    update.deletions = {"new.txt"};
    update.renames = {{"docs/readme.txt", "manual.txt"}, {"ef-1.1.exe", "sp.exe"}};
    update.executables = {{"sp", "sp.exe"}};
    game.graph.transitions = {patch, update};
    game.evidence.layerTokens = {{"patch", "patch-token"}, {"update", "update-token"}};
    return game;
}

void testOfficialChanges(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    writeFile(fixture.game / "old" / "a.txt", "old");
    writeFile(fixture.game / "swap1", "one");
    writeFile(fixture.game / "swap2", "two");
    writeFile(fixture.game / "readme.txt", "base readme");
    writeFile(fixture.game / "ef.exe", "exe");
    writeFile(fixture.game / "Manual.txt", "old manual");
    const auto session = fixture.startGame(officialGame(tmp), {"patch", "update"});
    if (!session)
        return;
    const auto layers = contentSearchLayers(*session);
    CHECK(layers.size() == 4 && layers[0].id == "official:patch" && layers[1].id == "official:update");

    SearchSet set;
    fixture.base(set);
    CHECK(succeeded(mountContentSession(*session, set, 100, 10)));
    CHECK(set.topView() == 110);
    // The mods sit over every official change.
    CHECK(readFile(set, "asset") == "beta");
    CHECK(!set.has("only-base") && !set.has("old/a.txt"));
    // Renames happen at once, so two names can swap.
    CHECK(readFile(set, "swap1") == "two" && readFile(set, "swap2") == "one");
    // A later layer changes what an earlier one renamed, and its files.
    CHECK(!set.has("readme.txt") && !set.has("docs/readme.txt") && readFile(set, "MANUAL.TXT") == "base readme");
    // A layer's own files sit over its changes, even to a name it deletes.
    CHECK(readFile(set, "new.txt") == "update new" && readFile(set, "update.txt") == "update");
    CHECK(!set.has("ef.exe") && !set.has("ef-1.1.exe") && readFile(set, "sp.exe") == "exe");
    CHECK((set.list() == std::vector<std::string>{"Asset", "game.dll", "manual.txt", "maps/alpha.map", "New.txt",
                                                  "sp.exe", "swap1", "swap2", "update.txt"}));

    // Reads of every kind go to the renamed file, and the wrapped install
    // still shows what it is.
    const Archive *install = set.find("sp.exe");
    CHECK(install && &install->underlying() != install && install->describe() == fixture.game.generic_string());
    std::unique_ptr<ContentReader> reader;
    std::vector<uint8_t> bytes;
    CHECK(install && !install->openReader("SWAP1", {16, 16}, reader) && reader && !reader->read(3, bytes) &&
          std::string(bytes.begin(), bytes.end()) == "two");
    CHECK(install && !install->readRange("swap2", 1, 2, 16, bytes) && std::string(bytes.begin(), bytes.end()) == "ne");
    CHECK(install && install->readRange("ef.exe", 0, 1, 16, bytes) && install->openReader("ef.exe", {16, 16}, reader));
    CHECK(install && install->read("old/a.txt", bytes));
    // A renamed file replaces the one that had its new name.
    const auto listed = install ? install->list() : std::vector<std::string>{};
    CHECK(std::count_if(listed.begin(), listed.end(),
                        [](const std::string &name) { return normalizeArchiveName(name) == "manual.txt"; }) == 1);

    // An archive the engine adds below the layers later is changed too.
    writeFile(tmp / "late" / "old" / "b.txt", "late");
    writeFile(tmp / "late" / "swap1", "late");
    auto late = std::make_unique<DirectoryArchive>();
    CHECK(!late->open(tmp / "late"));
    set.add(std::move(late), 1);
    CHECK(!set.has("old/b.txt") && readFile(set, "swap2") == "late");

    // Each role runs the file its last layer names, followed down to where
    // it is.
    ContentExecutable sp;
    CHECK(succeeded(contentExecutable(*session, "sp", sp)));
    CHECK(sp.layer.empty() && sp.name == "ef.exe" && sp.path.empty());
    ContentExecutable mp;
    CHECK(succeeded(contentExecutable(*session, "mp", mp)));
    CHECK(mp.layer == "official:patch" && mp.name == "GAME.DLL" &&
          std::filesystem::equivalent(mp.path, tmp / "patch" / "game.dll"));
    ContentExecutable swapped;
    CHECK(succeeded(contentExecutable(*session, "swapped", swapped)));
    CHECK(swapped.layer.empty() && swapped.name == "swap1");
    ContentExecutable none{"x", "y", "z"};
    CHECK(succeeded(contentExecutable(*session, "server", none)));
    CHECK(none.layer.empty() && none.name.empty() && none.path.empty());
}

void testViews(const std::filesystem::path &tmp) {
    writeFile(tmp / "files" / "x", "x");
    const auto open = [&] {
        auto archive = std::make_unique<DirectoryArchive>();
        CHECK(!archive->open(tmp / "files"));
        return archive;
    };
    const auto hideAll = [](std::unique_ptr<Archive> archive) {
        return hideContentNames(std::move(archive), [](std::string_view) { return true; });
    };
    // A view reaches below its priority, not at it, before and after.
    SearchSet set;
    set.add(open(), 10);
    CHECK(succeeded(set.addView(10, hideAll)) && set.has("x"));
    set.add(open(), 10);
    CHECK(set.has("x") && set.size() == 2);
    set.clear();
    set.add(open(), 9);
    CHECK(succeeded(set.addView(10, hideAll)) && !set.has("x"));
    CHECK(succeeded(set.addView(10, hideAll)) && set.topView() == 10);
}

void testOfficialRefusals(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    writeFile(fixture.game / "ef.exe", "exe");
    // An executable a layer below deletes, or renames away.
    auto game = officialGame(tmp);
    game.graph.transitions[1].executables = {{"sp", "old/a.txt"}};
    auto session = fixture.startGame(game, {"patch", "update"});
    ContentExecutable out;
    CHECK(session && contentExecutable(*session, "sp", out));
    game.graph.transitions[1].executables = {{"sp", "EF.exe"}};
    session = fixture.startGame(game, {"patch", "update"});
    CHECK(session && contentExecutable(*session, "sp", out));
    CHECK(out.layer.empty() && out.name.empty());

    // A graph whose layer renames what it deletes is refused before launch.
    game.graph.transitions[0].renames = {{"old/a.txt", "a.txt"}};
    std::optional<ContentSessionReview> review;
    CHECK(fixture.manager.prepareLaunch(game, review));

    // A layer that only deletes, or only renames, changes what is below it.
    game = officialGame(tmp);
    game.graph.transitions[1].renames.clear();
    game.graph.transitions[1].executables.clear();
    std::filesystem::remove(tmp / "update" / "New.txt");
    session = fixture.startGame(game, {"patch", "update"});
    SearchSet deleting;
    fixture.base(deleting);
    CHECK(session && succeeded(mountContentSession(*session, deleting, 100, 10)) && !deleting.has("new.txt"));
    game.graph.transitions[1] = officialGame(tmp).graph.transitions[1];
    game.graph.transitions[1].deletions.clear();
    session = fixture.startGame(game, {"patch", "update"});
    SearchSet renaming;
    fixture.base(renaming);
    CHECK(session && succeeded(mountContentSession(*session, renaming, 100, 10)) && renaming.has("sp.exe"));

    // Views go lowest first, and the layers above any already there.
    SearchSet set;
    fixture.base(set);
    const auto keep = [](std::unique_ptr<Archive> archive) { return archive; };
    CHECK(set.addView(5, nullptr));
    CHECK(succeeded(set.addView(200, keep)));
    CHECK(set.addView(150, keep) && set.topView() == 200);
    // Refused before anything is added, even when the first layer has no
    // view to add.
    game = officialGame(tmp);
    game.graph.transitions[0].deletions.clear();
    game.graph.transitions[0].renames.clear();
    session = fixture.startGame(game, {"patch", "update"});
    CHECK(session && mountContentSession(*session, set, 100, 10));
    CHECK(set.size() == 1 && set.topView() == 200);
    set.clear();
    CHECK(!set.topView());
}

void testStoredLayers(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    const auto store = fixture.manager.officialStore();
    CHECK(!store.empty());
    OfficialLayerPlan plan;
    plan.id = "patch";
    plan.sourceRelease = std::string(kBaseContentRelease);
    plan.resultRelease = "1.1";
    plan.deletions = {"only-base"};
    plan.files = {{"patch-only", [](const std::filesystem::path &to) {
                       writeFile(to, "patch");
                       return Error::success();
                   }}};
    OfficialLayerManifest manifest;
    CHECK(succeeded(storeOfficialLayer(store, plan, manifest)));

    // The engine knows nothing of it; the manager adds what is stored.
    const auto game = baseContentGame("idtech3", "stvef", "install", {true, true});
    ContentGame stored;
    std::vector<OfficialLayerProblem> problems;
    CHECK(succeeded(fixture.manager.officialGame(game, stored, problems)) && problems.empty());
    std::vector<OfficialReleaseChoice> choices;
    CHECK(succeeded(officialReleaseChoices(stored, choices)));
    CHECK((choices == std::vector<OfficialReleaseChoice>{{std::string(kBaseContentRelease), {}}, {"1.1", {"patch"}}}));

    const auto session = fixture.startGame(game, choices[1].layers);
    CHECK(session && session->plan().officialContent().size() == 1);
    if (session && session->plan().officialContent().size() == 1)
        CHECK(session->plan().officialContent()[0].folder == officialLayerFiles(store, "patch") &&
              session->plan().effectiveRelease() == "1.1");
    SearchSet set;
    fixture.base(set);
    CHECK(session && succeeded(mountContentSession(*session, set, 100, 10)));
    CHECK(readFile(set, "patch-only") == "patch" && !set.has("only-base") && readFile(set, "asset") == "beta");

    // A layer changed after the review fails the start.
    std::optional<ContentSessionReview> review;
    CHECK(succeeded(fixture.manager.prepareLaunch(game, review)) && review);
    writeFile(officialLayerFiles(store, "patch") / "patch-only", "changed");
    std::shared_ptr<const ContentSession> started;
    CHECK(review && fixture.manager.startLaunch(game, *review, false, started) && !started);
    // And one that doesn't check is left out, so a profile choosing it can't start.
    CHECK(succeeded(fixture.manager.officialGame(game, stored, problems)));
    CHECK(problems.size() == 1 && problems[0].id == "patch" && stored == game);
    CHECK(fixture.manager.prepareLaunch(game, review));
    // The game as installed still starts.
    CHECK(succeeded(fixture.manager.setOfficial(fixture.profile, {})));
    CHECK(succeeded(fixture.manager.prepareLaunch(game, review)) && review);

    // Without a profile, the release the target chose.
    std::vector<OfficialContent> vanilla{OfficialContent{}};
    CHECK(succeeded(fixture.manager.vanillaLaunch(game, vanilla)) && vanilla.empty());
    CHECK(fixture.manager.setTargetOfficial({"Patch"}) && fixture.manager.targetOfficial().empty());
    CHECK(succeeded(fixture.manager.setTargetOfficial({"patch"})));
    CHECK((fixture.manager.targetOfficial() == std::vector<std::string>{"patch"}));
    // A layer that doesn't check can't be played.
    CHECK(fixture.manager.vanillaLaunch(game, vanilla) && vanilla.empty());
    writeFile(officialLayerFiles(store, "patch") / "patch-only", "patch");
    CHECK(succeeded(fixture.manager.vanillaLaunch(game, vanilla)) && vanilla.size() == 1);
    SearchSet plain;
    fixture.base(plain);
    CHECK(succeeded(mountOfficialContent(vanilla, plain, 100, 10)));
    CHECK(readFile(plain, "patch-only") == "patch" && !plain.has("only-base") && readFile(plain, "asset") == "base");
    CHECK(officialSearchLayers(vanilla).size() == 1 && officialSearchLayers(vanilla)[0].id == "official:patch");
    // Kept in reluva.ini, read again with the rest.
    ContentManager reopened;
    CHECK(succeeded(reopened.open({fixture.data, fixture.data, fixture.data, fixture.data}, fixture.main, "Elite Force",
                                  "stvef", fixture.game)));
    CHECK((reopened.targetOfficial() == std::vector<std::string>{"patch"}));
    // A release made another way than the one chosen, or a layer gone.
    CHECK(succeeded(fixture.manager.setTargetOfficial({"gone"})));
    Error gone = fixture.manager.vanillaLaunch(game, vanilla);
    CHECK(gone && gone.message == "The game's official content isn't installed: gone" && vanilla.size() == 1);
    auto twoSteps = game;
    OfficialContent first;
    first.id = "first";
    first.sourceRelease = std::string(kBaseContentRelease);
    first.resultRelease = "1.0.5";
    OfficialContent second;
    second.id = "second";
    second.sourceRelease = "1.0.5";
    second.resultRelease = "1.1";
    twoSteps.graph.releases.push_back({"1.0.5", {}, {}, {}});
    twoSteps.graph.releases.push_back({"1.1", {}, {}, {}});
    twoSteps.graph.transitions = {first, second};
    twoSteps.evidence.layerTokens = {{"first", "t"}, {"second", "t"}};
    CHECK(succeeded(fixture.manager.setTargetOfficial({"first", "second"})));
    CHECK(fixture.manager.vanillaLaunch(twoSteps, vanilla) && vanilla.size() == 1);
    CHECK(succeeded(fixture.manager.setTargetOfficial({})) && fixture.manager.targetOfficial().empty());
    // Edited by hand into something no choice is.
    Config edited;
    CHECK(!edited.load(fixture.main));
    edited.set("Elite Force", "content.release_layers", "Patch");
    CHECK(!edited.save());
    CHECK(succeeded(reopened.open({fixture.data, fixture.data, fixture.data, fixture.data}, fixture.main, "Elite Force",
                                  "stvef", fixture.game)));
    Error unreadable = reopened.vanillaLaunch(game, vanilla);
    CHECK(unreadable && unreadable.message == "The game's chosen release is unreadable; choose it again");

    // A target that never had a profile has no store yet.
    Config config;
    CHECK(!config.load(fixture.main));
    config.set("Other", "engine", "idtech3");
    config.set("Other", "gameid", "stvef");
    config.set("Other", "path", fixture.game.string());
    CHECK(!config.save());
    ContentManager other;
    CHECK(succeeded(other.open({fixture.data, fixture.data, fixture.data, fixture.data}, fixture.main, "Other", "stvef",
                               fixture.game)));
    CHECK(other.officialStore().empty());
    CHECK(succeeded(other.officialGame(game, stored, problems)) && stored == game && problems.empty());
}

void testKeptLayers(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    std::string other;
    CHECK(succeeded(fixture.manager.createProfile("Other", other)));
    CHECK(succeeded(fixture.manager.setOfficial(other, {"elsewhere"})));
    writeFile(fixture.game / "patch-only", "patch");

    OfficialLayerSplit split;
    split.plan.id = "patch";
    split.plan.kind = ContentKind::kOfficialPatch;
    split.plan.sourceRelease = std::string(kBaseContentRelease);
    split.plan.resultRelease = "1.1";
    split.files = {{"patch-only", fixture.game / "patch-only"}};
    CHECK(fixture.manager.keepOfficialLayers({split}, {"Patch"}) &&
          std::filesystem::exists(fixture.game / "patch-only"));
    CHECK(succeeded(fixture.manager.keepOfficialLayers({split}, {"patch"})));
    CHECK(!std::filesystem::exists(fixture.game / "patch-only"));
    std::vector<std::string> ids;
    CHECK(succeeded(listOfficialLayers(fixture.manager.officialStore(), ids)) &&
          (ids == std::vector<std::string>{"patch"}));

    // It plays as it did, without a profile and with the one that chose
    // nothing; a profile's own choice stays.
    CHECK((fixture.manager.targetOfficial() == std::vector<std::string>{"patch"}));
    CHECK((fixture.manager.findProfile(fixture.profile)->choices.officialContent == std::vector<std::string>{"patch"}));
    CHECK((fixture.manager.findProfile(other)->choices.officialContent == std::vector<std::string>{"elsewhere"}));
    const auto game = baseContentGame("idtech3", "stvef", "install", {true, true});
    std::vector<OfficialContent> vanilla;
    CHECK(succeeded(fixture.manager.vanillaLaunch(game, vanilla)) && vanilla.size() == 1);
    SearchSet set;
    fixture.base(set);
    CHECK(succeeded(mountOfficialContent(vanilla, set, 100, 10)) && readFile(set, "patch-only") == "patch");
}

// An add-on kept as layers (P9.2): stored beside the game's folder, which
// isn't written, then played without a profile and by each profile that
// played what the game did.
void testAddOnLayers(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto &manager = fixture.manager;
    std::string other;
    CHECK(succeeded(manager.createProfile("Other", other)));
    CHECK(succeeded(manager.setOfficial(other, {"elsewhere"})));
    writeFile(tmp / "addon" / "patch-only", "patch");
    writeFile(tmp / "addon" / "pack-only", "pack");
    auto files = std::make_shared<ImportPlan>();
    files->files.push_back({tmp / "addon" / "patch-only", "patch-only", 5});
    files->files.push_back({tmp / "addon" / "pack-only", "pack-only", 4});
    const auto layer = [&](const char *id, ContentKind kind, std::string from, std::string to, size_t file) {
        OfficialLayerPlan plan;
        plan.id = id;
        plan.kind = kind;
        plan.sourceRelease = std::move(from);
        plan.resultRelease = std::move(to);
        plan.files = {importLayerSource(files, files->files[file], files->files[file].to)};
        return plan;
    };
    const auto game = baseContentGame("idtech3", "stvef", "install", {true, true});
    const std::string base(kBaseContentRelease);
    const auto stored = [&] {
        std::vector<std::string> ids;
        Config config;
        CHECK(!config.load(fixture.main));
        CHECK(succeeded(storedOfficialLayers({fixture.data, fixture.data, fixture.data, fixture.data}, config,
                                             fixture.target, ids)));
        return ids;
    };
    CHECK(manager.storeAddOnLayers(game, {}));
    CHECK(stored().empty());

    const auto patch = layer("patch", ContentKind::kOfficialPatch, base, "1.1", 0);
    CHECK(succeeded(manager.storeAddOnLayers(game, {patch})));
    CHECK(!std::filesystem::exists(fixture.game / "patch-only"));
    CHECK((stored() == std::vector<std::string>{"patch"}));
    CHECK((manager.targetOfficial() == std::vector<std::string>{"patch"}));
    CHECK((manager.findProfile(fixture.profile)->choices.officialContent == std::vector<std::string>{"patch"}));
    CHECK((manager.findProfile(other)->choices.officialContent == std::vector<std::string>{"elsewhere"}));
    std::vector<OfficialContent> vanilla;
    CHECK(succeeded(manager.vanillaLaunch(game, vanilla)) && vanilla.size() == 1);
    SearchSet set;
    fixture.base(set);
    CHECK(succeeded(mountOfficialContent(vanilla, set, 100, 10)) && readFile(set, "patch-only") == "patch");

    // An expansion on the patched release, then the same again: kept once.
    const auto pack = layer("pack", ContentKind::kOfficialExpansion, "1.1", "1.1-pack", 1);
    for (int i = 0; i < 2; ++i) {
        CHECK(succeeded(manager.storeAddOnLayers(game, {pack})));
        CHECK((stored() == std::vector<std::string>{"pack", "patch"}));
        CHECK((manager.targetOfficial() == std::vector<std::string>{"patch", "pack"}));
        CHECK((manager.findProfile(fixture.profile)->choices.officialContent ==
               std::vector<std::string>{"patch", "pack"}));
    }
    // An expansion that brings its own copy of the patch it needs: the
    // patch stored already is kept as it is.
    const auto otherPatch = layer("patch", ContentKind::kOfficialPatch, base, "1.1", 1);
    CHECK(succeeded(manager.storeAddOnLayers(game, {otherPatch, pack})));
    CHECK((stored() == std::vector<std::string>{"pack", "patch"}));
    CHECK(manager.storeAddOnLayers(game, {otherPatch}));
    // A player's own choice of the patch alone stays, though the game's moves on.
    CHECK(succeeded(manager.setOfficial(fixture.profile, {"patch"})));
    const auto later = layer("later", ContentKind::kOfficialPatch, "1.1-pack", "1.2-pack", 0);
    CHECK(succeeded(manager.storeAddOnLayers(game, {later})));
    CHECK((manager.targetOfficial() == std::vector<std::string>{"patch", "pack", "later"}));
    CHECK((manager.findProfile(fixture.profile)->choices.officialContent == std::vector<std::string>{"patch"}));

    // One that no release of the game's leads to is kept, but not played.
    const auto stray = layer("stray", ContentKind::kOfficialPatch, "2.0", "2.1", 0);
    const Error unplayable = manager.storeAddOnLayers(game, {stray});
    CHECK(unplayable && unplayable.message.find("can't be made") != std::string::npos);
    CHECK((stored() == std::vector<std::string>{"later", "pack", "patch", "stray"}));
    CHECK((manager.targetOfficial() == std::vector<std::string>{"patch", "pack", "later"}));

    // What a start would play, without one (P9.3): the profile's layers
    // and native mod; without a profile, the game's own.
    std::vector<OfficialContent> played;
    std::optional<ContentNativeMod> native;
    CHECK(succeeded(manager.playedContent(game, played, native)) && played.size() == 1 && played[0].id == "patch" &&
          !native);
    CHECK(succeeded(manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(manager.setNative(fixture.profile, fixture.campaign)));
    // As the same folder, not the same text: Windows keeps it in its own
    // spelling.
    std::error_code error;
    CHECK(succeeded(manager.playedContent(game, played, native)) && native &&
          std::filesystem::equivalent(native->folder, fixture.mods / "campaign", error) &&
          native->info.name == "Campaign");
    CHECK(succeeded(manager.select("")));
    CHECK(succeeded(manager.playedContent(game, played, native)) && played.size() == 3 && played.back().id == "later" &&
          !native);
    CHECK(succeeded(manager.select(fixture.profile)));

    // A file that can't be read keeps nothing.
    auto missing = std::make_shared<ImportPlan>();
    missing->files.push_back({tmp / "addon" / "gone", "gone", 4});
    OfficialLayerPlan broken = layer("broken", ContentKind::kOfficialPatch, base, "1.5", 0);
    broken.files = {importLayerSource(missing, missing->files[0], "gone")};
    CHECK(manager.storeAddOnLayers(game, {broken}));
    CHECK((stored() == std::vector<std::string>{"later", "pack", "patch", "stray"}));
}

// Per-resource choices (P6.1): a chosen layer supplies its file whatever
// the order, only while it has it.
void testResourceChoices(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    writeFile(fixture.mods / "beta" / "beta-only", "beta");
    writeFile(fixture.mods / "beta" / "maps" / "alpha.map", "beta");
    auto &manager = fixture.manager;
    CHECK(succeeded(manager.chooseResource(fixture.profile, "ASSET", fixture.alpha)));
    CHECK(succeeded(manager.chooseResource(fixture.profile, "maps\\Alpha.map", "")));
    CHECK(succeeded(manager.chooseResource(fixture.profile, "beta-only", fixture.alpha)));
    CHECK(succeeded(manager.chooseResource(fixture.profile, "only-base", fixture.beta)));
    const auto *saved = manager.findProfile(fixture.profile);
    CHECK(saved && (saved->choices.resourceChoices == std::map<std::string, std::string>{
                                                          {"asset", fixture.alpha},
                                                          {"beta-only", fixture.alpha},
                                                          {"maps/alpha.map", ""},
                                                          {"only-base", fixture.beta},
                                                      }));
    const auto session = fixture.start();
    if (!session)
        return;
    SearchSet set;
    fixture.base(set);
    std::vector<std::string> unmet;
    CHECK(succeeded(mountContentSession(*session, set, 100, 10, openLooseContentLayer, &unmet)));
    // alpha's under beta's, the release's under both.
    CHECK(readFile(set, "asset") == "alpha");
    // The release hasn't got alpha.map, nor alpha beta-only, nor beta
    // only-base: those stay as the order has them, and are told.
    CHECK(readFile(set, "maps/alpha.map") == "beta" && readFile(set, "beta-only") == "beta" &&
          readFile(set, "only-base") == "base");
    CHECK(unmet.size() == 3);
    const auto names = set.list();
    CHECK((names == std::vector<std::string>{"asset", "beta-only", "maps/alpha.map", "only-base"}));

    // The release, chosen for a file it has, over both mods.
    CHECK(succeeded(manager.chooseResource(fixture.profile, "asset", "")));
    if (const auto again = fixture.start()) {
        SearchSet released;
        fixture.base(released);
        CHECK(succeeded(mountContentSession(*again, released, 100, 10)));
        CHECK(readFile(released, "asset") == "base" && readFile(released, "maps/alpha.map") == "beta");
    }

    // Only an enabled mod, and a file's name, can be chosen.
    CHECK(manager.chooseResource(fixture.profile, "asset", fixture.unused));
    CHECK(manager.chooseResource(fixture.profile, "../asset", fixture.alpha));
    CHECK(manager.chooseResource(fixture.profile, "reluva.mod.ini", fixture.alpha));
    CHECK(manager.chooseResource(fixture.profile, "", fixture.alpha));
    // A native mod the session doesn't mount supplies nothing: its choice
    // does nothing, and isn't told.
    CHECK(succeeded(manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(manager.chooseResource(fixture.profile, "asset", fixture.campaign)));
    if (const auto native = fixture.start()) {
        SearchSet plain;
        fixture.base(plain);
        std::vector<std::string> told;
        CHECK(succeeded(mountContentSession(*native, plain, 100, 10, openLooseContentLayer, &told)));
        CHECK(readFile(plain, "asset") == "beta" && told.size() == 3);
    }
    // Disabling a mod takes its choices with it; the others stay.
    CHECK(succeeded(manager.setEnabled(fixture.profile, fixture.campaign, false)));
    CHECK(succeeded(manager.setEnabled(fixture.profile, fixture.alpha, false)));
    saved = manager.findProfile(fixture.profile);
    CHECK(saved && (saved->choices.resourceChoices ==
                    std::map<std::string, std::string>{{"maps/alpha.map", ""}, {"only-base", fixture.beta}}));
    CHECK(succeeded(manager.unchooseResource(fixture.profile, "Only-Base")));
    saved = manager.findProfile(fixture.profile);
    CHECK(saved && saved->choices.resourceChoices.size() == 1);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_search", {
                                                                          {"loose layers", testLooseLayers},
                                                                          {"engine openers", testEngineOpeners},
                                                                          {"moved folder", testMovedFolder},
                                                                          {"official changes", testOfficialChanges},
                                                                          {"official refusals", testOfficialRefusals},
                                                                          {"views", testViews},
                                                                          {"stored layers", testStoredLayers},
                                                                          {"kept layers", testKeptLayers},
                                                                          {"add-on layers", testAddOnLayers},
                                                                          {"resource choices", testResourceChoices},
                                                                      });
