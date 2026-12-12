// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The adapter obligation checks (tests/support/content_acceptance.h): each
// must find what it is for, or an engine passing them proves nothing; then
// the shared launch path itself held to them.

#include "common/content_official.h"
#include "common/content_search.h"

#include "tests/support/content_acceptance.h"
#include "tests/support/content_fixture.h"

using namespace reluva;
using namespace reluva::test;

namespace {

// Lists a name it doesn't have: what an incoherent adapter would give.
class ListsMissing : public Archive {
public:
    std::vector<std::string> list() const override { return {"ghost.txt"}; }
    bool has(std::string_view) const override { return false; }
    Error read(std::string_view name, std::vector<uint8_t> &) const override {
        return Error::fail("Not found: " + std::string(name));
    }
    std::string describe() const override { return "ghost"; }
};

std::unique_ptr<Archive> folder(const std::filesystem::path &dir) {
    auto archive = std::make_unique<DirectoryArchive>();
    CHECK(!archive->open(dir));
    return archive;
}

// The number of problems a check reports, without failing the case.
size_t count(const std::vector<std::string> &problems) {
    return problems.size();
}

void testSnapshots(const std::filesystem::path &tmp) {
    writeFile(tmp / "source" / "kept", "same");
    writeFile(tmp / "source" / "changed", "before");
    writeFile(tmp / "source" / "removed", "gone");
    const auto before = snapshotFiles({tmp / "source", tmp / "saves"});
    CHECK(before.size() == 3);
    CHECK(count(checkUnchanged(before, snapshotFiles({tmp / "source", tmp / "saves"}))) == 0);
    writeFile(tmp / "source" / "changed", "after");
    std::filesystem::remove(tmp / "source" / "removed");
    writeFile(tmp / "source" / "added", "new");
    writeFile(tmp / "saves" / "game.sav", "saved");
    const auto after = snapshotFiles({tmp / "source", tmp / "saves"});
    CHECK(count(checkUnchanged(before, after)) == 4);
    CHECK(count(checkChangesWithin(before, after, {tmp / "saves"})) == 3);
    CHECK(count(checkChangesWithin(before, after, {tmp / "saves", tmp / "source"})) == 0);
    // A folder whose name starts like a writable one isn't inside it.
    CHECK(count(checkChangesWithin(before, after, {tmp / "sav"})) == 4);
}

void testFileChecks(const std::filesystem::path &tmp) {
    writeFile(tmp / "a" / "one.txt", "one");
    writeFile(tmp / "a" / "two.txt", "two");
    writeFile(tmp / "b" / "one.txt", "ONE");
    writeFile(tmp / "b" / "three.txt", "three");
    SearchSet first;
    first.add(folder(tmp / "a"), 0);
    SearchSet same;
    same.add(folder(tmp / "a"), 5);
    CHECK(count(checkSameFiles(first, same)) == 0);
    SearchSet other;
    other.add(folder(tmp / "a"), 0);
    other.add(folder(tmp / "b"), 1);
    // one.txt's bytes, and three.txt extra.
    CHECK(count(checkSameFiles(first, other)) == 2);
    CHECK(count(checkSameFiles(other, first)) == 2);

    CHECK(count(checkCoherentEnumeration(other)) == 0);
    other.add(std::make_unique<ListsMissing>(), 2);
    CHECK(count(checkCoherentEnumeration(other)) == 1);

    writeFile(tmp / "c" / "maps" / "marked.bsp", "nothing");
    writeFile(tmp / "c" / "inside.txt", "has MARKED-42 in it");
    SearchSet marked;
    marked.add(folder(tmp / "a"), 0);
    CHECK(count(checkMarkerAbsent(marked, "marked")) == 0);
    marked.add(folder(tmp / "c"), 1);
    CHECK(count(checkMarkerAbsent(marked, "MARKED")) == 2);
}

void testCodeOrigins(const std::filesystem::path &tmp) {
    writeFile(tmp / "game" / "vm" / "game.qvm", "trusted");
    writeFile(tmp / "mod" / "vm" / "ui.qvm", "mod code");
    writeFile(tmp / "mod" / "art.tga", "art");
    const auto isCode = [](const std::string &name) { return name.rfind("vm/", 0) == 0; };
    SearchSet set;
    set.add(folder(tmp / "game"), 0);
    CHECK(count(checkCodeOrigins(set, isCode, {tmp / "game"})) == 0);
    set.add(folder(tmp / "mod"), 1);
    CHECK(count(checkCodeOrigins(set, isCode, {tmp / "game"})) == 1);
    // A folder whose name starts like a trusted one isn't trusted.
    CHECK(count(checkCodeOrigins(set, isCode, {tmp / "ga"})) == 2);

    // Hidden, the mod's code can't be reached by any path; the rest can.
    SearchSet hidden;
    hidden.add(folder(tmp / "game"), 0);
    auto mod = hideContentNames(folder(tmp / "mod"), [](std::string_view name) { return name.rfind("vm/", 0) == 0; });
    std::vector<uint8_t> bytes;
    CHECK(!mod->has("VM/UI.QVM") && mod->read("vm/ui.qvm", bytes) && mod->readRange("vm/ui.qvm", 0, 1, 1, bytes));
    std::unique_ptr<ContentReader> reader;
    CHECK(mod->openReader("vm/ui.qvm", {16, 16}, reader) && !reader);
    CHECK(mod->has("art.tga") && !mod->read("art.tga", bytes));
    CHECK(mod->describe() == folder(tmp / "mod")->describe());
    hidden.add(std::move(mod), 1);
    CHECK(count(checkCodeOrigins(hidden, isCode, {tmp / "game"})) == 0);
    CHECK((hidden.list() == std::vector<std::string>{"art.tga", "vm/game.qvm"}));
    CHECK(count(checkCoherentEnumeration(hidden)) == 0);
}

// The shared path itself, with the default loose opener: a profile's
// overlays over the base game, nothing else.
void testSharedPath(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    writeFile(fixture.mods / "unused" / "marker-unused.txt", "MARKER");
    writeFile(fixture.mods / "Story" / "story.txt", "MARKER");
    const auto sources = snapshotFiles({fixture.game, fixture.mods});

    // An empty profile gives what no profile gives.
    std::string empty;
    CHECK(succeeded(fixture.manager.createProfile("Empty", empty)));
    CHECK(succeeded(fixture.manager.select(empty)));
    SearchSet vanilla;
    fixture.base(vanilla);
    SearchSet none;
    fixture.base(none);
    if (const auto session = fixture.start())
        CHECK(succeeded(mountContentSession(*session, none, 100, 10)));
    else
        fail("no session for an empty profile");
    expectNone(checkSameFiles(vanilla, none), "same as without RMS");

    CHECK(succeeded(fixture.manager.select(fixture.profile)));
    const auto session = fixture.start();
    if (!session)
        return;
    SearchSet set;
    fixture.base(set);
    CHECK(succeeded(mountContentSession(*session, set, 100, 10)));
    expectNone(checkCoherentEnumeration(set), "coherent enumeration");
    expectNone(checkMarkerAbsent(set, "MARKER"), "disabled content absent");
    expectNone(checkUnchanged(sources, snapshotFiles({fixture.game, fixture.mods})), "sources unchanged");
}

OfficialLayerSource text(std::string name, std::string bytes) {
    return {std::move(name), [bytes = std::move(bytes)](const std::filesystem::path &to) {
                writeFile(to, bytes);
                return Error::success();
            }};
}

OfficialLayerPlan layerPlan(std::string id, std::string source, std::string result,
                            std::vector<OfficialLayerSource> files) {
    OfficialLayerPlan plan;
    plan.id = std::move(id);
    plan.kind = ContentKind::kOfficialPatch;
    plan.sourceRelease = std::move(source);
    plan.resultRelease = std::move(result);
    plan.files = std::move(files);
    return plan;
}

void testOfficialSealed(const std::filesystem::path &tmp) {
    const auto store = tmp / "official";
    OfficialLayerManifest manifest;
    CHECK(succeeded(storeOfficialLayer(store, layerPlan("patch", "1.0", "1.1", {text("data", "patch")}), manifest)));
    const auto layer = officialContentFromLayer(store, manifest);
    const std::map<std::string, std::string> tokens{{"patch", officialLayerToken(manifest)}};
    CHECK(count(checkOfficialSealed(store, {layer}, tokens)) == 0);
    // Evidence for another layer, a layer from elsewhere, one not stored.
    CHECK(count(checkOfficialSealed(store, {layer}, {{"patch", "sha256:other"}})) == 1);
    CHECK(count(checkOfficialSealed(store, {layer}, {})) == 1);
    auto moved = layer;
    moved.folder = tmp / "elsewhere";
    CHECK(count(checkOfficialSealed(store, {moved}, tokens)) == 1);
    auto missing = layer;
    missing.id = "missing";
    missing.folder = officialLayerFiles(store, "missing");
    CHECK(count(checkOfficialSealed(store, {missing}, tokens)) == 1);
    // A byte changed in place, which a launch's size check doesn't see.
    writeFile(officialLayerFiles(store, "patch") / "data", "PATCH");
    CHECK(count(checkOfficialSealed(store, {layer}, tokens)) == 1);
}

// The official path: a release played from its layers is the release as
// installed, and nothing else.
void testOfficialPath(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.alpha, false)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.beta, false)));
    const auto store = fixture.manager.officialStore();
    const std::string base(kBaseContentRelease);
    OfficialLayerManifest manifest;
    auto patch = layerPlan("patch", base, "1.1",
                           {text("asset", "patched"), text("patch-only", "patch"), text("game.dll", "patched code")});
    patch.deletions = {"only-base"};
    patch.executables = {{"sp-game", "game.dll"}};
    CHECK(succeeded(storeOfficialLayer(store, patch, manifest)));
    CHECK(succeeded(
        storeOfficialLayer(store, layerPlan("expansion", "1.1", "1.1x", {text("expansion", "MARKER-X")}), manifest)));
    // The same release installed flat, as its own setup would leave it.
    writeFile(tmp / "flat" / "asset", "patched");
    writeFile(tmp / "flat" / "patch-only", "patch");
    writeFile(tmp / "flat" / "game.dll", "patched code");
    SearchSet flat;
    flat.add(folder(tmp / "flat"), 0);
    const auto sources = snapshotFiles({fixture.game, store});

    const auto game = baseContentGame("idtech3", "stvef", "install", {true, true});
    const auto session = fixture.startGame(game, {"patch"});
    if (!session)
        return;
    SearchSet set;
    fixture.base(set);
    CHECK(succeeded(mountContentSession(*session, set, 100, 10)));
    expectNone(checkSameFiles(flat, set), "the release as installed");
    expectNone(checkCoherentEnumeration(set), "coherent enumeration");
    expectNone(checkMarkerAbsent(set, "MARKER-X"), "layers not chosen absent");
    expectNone(checkOfficialSealed(store, session->plan().officialContent(), session->game().evidence.layerTokens),
               "verified layers");
    ContentExecutable code;
    CHECK(succeeded(contentExecutable(*session, "sp-game", code)) &&
          code.path == officialLayerFiles(store, "patch") / "game.dll");

    // Without a profile, the same.
    CHECK(succeeded(fixture.manager.select("")));
    CHECK(succeeded(fixture.manager.setTargetOfficial({"patch"})));
    std::vector<OfficialContent> layers;
    CHECK(succeeded(fixture.manager.vanillaLaunch(game, layers)));
    SearchSet vanilla;
    fixture.base(vanilla);
    CHECK(succeeded(mountOfficialContent(layers, vanilla, 100, 10)));
    expectNone(checkSameFiles(flat, vanilla), "the release as installed, without a profile");
    ContentGame stored;
    std::vector<OfficialLayerProblem> problems;
    CHECK(succeeded(fixture.manager.officialGame(game, stored, problems)));
    expectNone(checkOfficialSealed(store, layers, stored.evidence.layerTokens), "verified layers, without a profile");
    expectNone(checkUnchanged(sources, snapshotFiles({fixture.game, store})), "sources unchanged");
}

// Community metadata never makes official content: a mod can't call
// itself a patch, nor be chosen as one.
void testCommunityNotOfficial(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    for (const char *type : {"official-patch", "expansion", "base", "patch"}) {
        writeFile(fixture.mods / type / "reluva.mod.ini", std::string("[mod]\nschema=1\ntype=") + type + "\n");
        std::string id;
        if (succeeded(fixture.manager.addModFolder(fixture.mods / type, id))) {
            const auto *mod = fixture.manager.findMod(id);
            CHECK(mod && mod->observed.kind != ContentKind::kOfficialPatch &&
                  mod->observed.kind != ContentKind::kOfficialExpansion && mod->observed.kind != ContentKind::kBase);
        }
    }
    // A mod's ID chosen as a release is no layer of the game's.
    CHECK(succeeded(fixture.manager.setOfficial(fixture.profile, {fixture.alpha})));
    std::optional<ContentSessionReview> review;
    const auto game = baseContentGame("idtech3", "stvef", "install", {true, true});
    CHECK(fixture.manager.prepareLaunch(game, review) && !review);
    CHECK(succeeded(fixture.manager.setTargetOfficial({fixture.alpha})));
    std::vector<OfficialContent> layers;
    CHECK(fixture.manager.vanillaLaunch(game, layers) && layers.empty());
    // A layer stored as a mod's kind isn't one.
    OfficialLayerManifest manifest;
    auto plan = layerPlan("community", std::string(kBaseContentRelease), "1.1", {text("data", "mod")});
    plan.kind = ContentKind::kCompatibilityPatch;
    CHECK(storeOfficialLayer(fixture.manager.officialStore(), plan, manifest));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_acceptance",
                                        {
                                            {"snapshots", testSnapshots},
                                            {"file checks", testFileChecks},
                                            {"code origins", testCodeOrigins},
                                            {"shared path", testSharedPath},
                                            {"official sealed", testOfficialSealed},
                                            {"official path", testOfficialPath},
                                            {"community not official", testCommunityNotOfficial},
                                        });
