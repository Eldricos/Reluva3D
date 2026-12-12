// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_official.h"

#include "common/sha256.h"
#include "tests/support/test.h"

#include <fstream>
#include <iterator>

using namespace reluva;

namespace {

void writeText(const std::filesystem::path &path, const std::string &text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

std::string digest(const std::string &text) {
    Sha256 hash;
    hash.update(text.data(), text.size());
    return hash.hexDigest();
}

OfficialLayerSource text(std::string name, const std::string &bytes) {
    return {std::move(name), [bytes](const std::filesystem::path &to) {
                writeText(to, bytes);
                return Error::success();
            }};
}

OfficialLayerPlan patchPlan() {
    OfficialLayerPlan plan;
    plan.id = "patch-1.2";
    plan.kind = ContentKind::kOfficialPatch;
    plan.sourceRelease = "1.0";
    plan.resultRelease = "1.2";
    plan.files = {text("baseEF/pak2.pk3", "pak two"), text("baseEF/pak1.pk3", "pak one"),
                  text("efgamex86.dll", "game code")};
    plan.deletions = {"old/", "baseEF/readme.txt"};
    plan.renames = {{"baseEF/a.cfg", "baseEF/b.cfg"}};
    plan.executables = {{"sp-game", "efgamex86.dll"}};
    return plan;
}

bool fails(const Error &error) {
    return static_cast<bool>(error);
}

void testStore(const std::filesystem::path &tmp) {
    const auto store = tmp / "official";
    OfficialLayerManifest manifest;
    CHECK(!storeOfficialLayer(store, patchPlan(), manifest));
    CHECK(manifest.id == "patch-1.2" && manifest.kind == ContentKind::kOfficialPatch &&
          manifest.sourceRelease == "1.0" && manifest.resultRelease == "1.2");
    CHECK(manifest.files.size() == 3);
    if (manifest.files.size() == 3) {
        CHECK(manifest.files[0].name == "baseEF/pak1.pk3" && manifest.files[1].name == "baseEF/pak2.pk3" &&
              manifest.files[2].name == "efgamex86.dll");
        CHECK(manifest.files[0].size == 7 && manifest.files[0].sha256 == digest("pak one"));
    }
    CHECK((manifest.deletions == std::vector<std::string>{"baseEF/readme.txt", "old/"}));
    CHECK(std::filesystem::is_regular_file(officialLayerFiles(store, "patch-1.2") / "baseEF" / "pak1.pk3"));
    const auto item = officialContentFromLayer(store, manifest);
    CHECK(item.id == "patch-1.2" && item.kind == ContentKind::kOfficialPatch && item.sourceRelease == "1.0" &&
          item.resultRelease == "1.2" && item.folder == officialLayerFiles(store, "patch-1.2") &&
          item.required.empty() && item.conflicts.empty());
    CHECK((item.deletions == std::unordered_set<std::string>{"baseEF/readme.txt", "old/"}));
    CHECK(item.renames == manifest.renames && item.executables == manifest.executables && !item.renames.empty());

    OfficialLayerManifest checked;
    CHECK(!checkOfficialLayer(store, "patch-1.2", OfficialLayerCheck::kHashes, checked) && checked == manifest);
    std::vector<std::string> ids;
    CHECK(!listOfficialLayers(store, ids) && (ids == std::vector<std::string>{"patch-1.2"}));
    // No staging left behind.
    size_t entries = 0;
    for (const auto &entry : std::filesystem::directory_iterator(store)) {
        (void)entry;
        ++entries;
    }
    CHECK(entries == 1);

    // The token covers every byte, through each file's digest.
    const std::string token = officialLayerToken(manifest);
    CHECK(token.rfind("sha256:", 0) == 0 && token.size() == 71);
    auto changed = manifest;
    changed.files[0].sha256 = digest("other");
    CHECK(officialLayerToken(changed) != token);

    // Stored again: the same files are kept, other files refused.
    OfficialLayerManifest again;
    CHECK(!storeOfficialLayer(store, patchPlan(), again) && again == manifest);
    auto other = patchPlan();
    other.files[0] = text("baseEF/pak2.pk3", "a different pak");
    CHECK(fails(storeOfficialLayer(store, other, again)) && again == manifest);
    CHECK(!listOfficialLayers(store, ids) && ids.size() == 1);
}

void testCheck(const std::filesystem::path &tmp) {
    const auto store = tmp / "official";
    OfficialLayerManifest manifest;
    CHECK(!storeOfficialLayer(store, patchPlan(), manifest));
    const auto files = officialLayerFiles(store, "patch-1.2");
    OfficialLayerManifest out;

    // Same size, other bytes: only hashing tells.
    writeText(files / "baseEF" / "pak1.pk3", "pak 1!!");
    CHECK(!checkOfficialLayer(store, "patch-1.2", OfficialLayerCheck::kSizes, out));
    out = {};
    CHECK(fails(checkOfficialLayer(store, "patch-1.2", OfficialLayerCheck::kHashes, out)) && out.id.empty());
    writeText(files / "baseEF" / "pak1.pk3", "pak one");
    CHECK(!checkOfficialLayer(store, "patch-1.2", OfficialLayerCheck::kHashes, out));

    // Another size, a file more or less, something beside the files.
    writeText(files / "baseEF" / "pak1.pk3", "pak one, longer");
    CHECK(fails(checkOfficialLayer(store, "patch-1.2", OfficialLayerCheck::kSizes, out)));
    writeText(files / "baseEF" / "pak1.pk3", "pak one");
    writeText(files / "extra.txt", "x");
    CHECK(fails(checkOfficialLayer(store, "patch-1.2", OfficialLayerCheck::kSizes, out)));
    std::filesystem::remove(files / "extra.txt");
    std::filesystem::remove(files / "efgamex86.dll");
    CHECK(fails(checkOfficialLayer(store, "patch-1.2", OfficialLayerCheck::kSizes, out)));
    writeText(files / "efgamex86.dll", "game code");
    CHECK(!checkOfficialLayer(store, "patch-1.2", OfficialLayerCheck::kHashes, out));
    writeText(store / "patch-1.2" / "notes.txt", "x");
    CHECK(fails(checkOfficialLayer(store, "patch-1.2", OfficialLayerCheck::kSizes, out)));
    std::filesystem::remove(store / "patch-1.2" / "notes.txt");

    // A link in place of a file.
    std::error_code ec;
    std::filesystem::remove(files / "efgamex86.dll");
    std::filesystem::create_symlink(tmp / "elsewhere.dll", files / "efgamex86.dll", ec);
    if (!ec) {
        writeText(tmp / "elsewhere.dll", "game code");
        CHECK(fails(checkOfficialLayer(store, "patch-1.2", OfficialLayerCheck::kSizes, out)));
        std::filesystem::remove(files / "efgamex86.dll");
    }
    writeText(files / "efgamex86.dll", "game code");

    // A manifest edited by hand.
    const auto manifestPath = store / "patch-1.2" / "layer.ini";
    std::string text = encodeOfficialLayerManifest(manifest);
    writeText(manifestPath, text + "\n");
    CHECK(fails(checkOfficialLayer(store, "patch-1.2", OfficialLayerCheck::kSizes, out)));
    writeText(manifestPath, text);
    CHECK(!checkOfficialLayer(store, "patch-1.2", OfficialLayerCheck::kSizes, out));
    CHECK(fails(checkOfficialLayer(store, "missing", OfficialLayerCheck::kSizes, out)));
    // A layer's folder under another name.
    std::filesystem::copy(store / "patch-1.2", store / "patch-1.3", std::filesystem::copy_options::recursive);
    CHECK(fails(checkOfficialLayer(store, "patch-1.3", OfficialLayerCheck::kSizes, out)));
    // What isn't a layer isn't listed: a staging folder, a name no id has.
    std::filesystem::copy(store / "patch-1.2", store / ".rms-stage-abc", std::filesystem::copy_options::recursive);
    std::filesystem::copy(store / "patch-1.2", store / "Not An Id", std::filesystem::copy_options::recursive);
    std::filesystem::create_directories(store / "empty");
    std::vector<std::string> ids;
    CHECK(!listOfficialLayers(store, ids) && (ids == std::vector<std::string>{"patch-1.2", "patch-1.3"}));
    CHECK(!listOfficialLayers(tmp / "nothing", ids) && ids.empty());
    CHECK(fails(checkOfficialLayer(store, "../official", OfficialLayerCheck::kSizes, out)));
}

void testRefusedPlans(const std::filesystem::path &tmp) {
    const auto store = tmp / "official";
    OfficialLayerManifest out;
    const auto refused = [&](const OfficialLayerPlan &plan) { return fails(storeOfficialLayer(store, plan, out)); };
    auto plan = patchPlan();
    plan.files.push_back(text("../escape.txt", "x"));
    CHECK(refused(plan));
    CHECK(!std::filesystem::exists(tmp / "escape.txt"));
    plan = patchPlan();
    plan.files.push_back(text("BASEEF/PAK1.PK3", "x"));
    CHECK(refused(plan));
    plan = patchPlan();
    plan.files.push_back(text("reluva.mod.ini", "x"));
    CHECK(refused(plan));
    plan = patchPlan();
    plan.kind = ContentKind::kCommunityOverlay;
    CHECK(refused(plan));
    plan = patchPlan();
    plan.sourceRelease.clear();
    CHECK(refused(plan));
    plan = patchPlan();
    plan.kind = ContentKind::kBase;
    plan.sourceRelease.clear();
    CHECK(refused(plan)); // deletes and renames with nothing below
    plan.deletions.clear();
    plan.renames.clear();
    plan.id = "base";
    CHECK(!storeOfficialLayer(store, plan, out) && out.kind == ContentKind::kBase);
    plan = patchPlan();
    plan.id = "Patch";
    CHECK(refused(plan));
    plan = patchPlan();
    plan.executables = {{"sp game", "efgamex86.dll"}};
    CHECK(refused(plan));
    plan = patchPlan();
    plan.renames = {{"a.cfg", "A.CFG"}};
    CHECK(refused(plan));
    plan.renames = {{"old/a.cfg", "a.cfg"}};
    CHECK(refused(plan)); // renames what it deletes

    // A digest the catalog knows, and bytes that don't match it.
    plan = patchPlan();
    plan.id = "known";
    plan.files[0].sha256 = digest("pak two");
    CHECK(!storeOfficialLayer(store, plan, out));
    plan.id = "known-wrong";
    plan.files[0].sha256 = digest("not pak two");
    CHECK(refused(plan));
    // A source that fails, or writes more than it was asked for.
    plan = patchPlan();
    plan.id = "failing";
    plan.files[0].write = [](const std::filesystem::path &) { return Error::fail("unreadable"); };
    CHECK(refused(plan));
    plan.files[0] = {"extra.pk3", [](const std::filesystem::path &to) {
                         writeText(to, "x");
                         writeText(to.parent_path() / "sneaked.pk3", "y");
                         return Error::success();
                     }};
    CHECK(refused(plan));
    std::vector<std::string> ids;
    CHECK(!listOfficialLayers(store, ids) && (ids == std::vector<std::string>{"base", "known"}));
    size_t entries = 0;
    for (const auto &entry : std::filesystem::directory_iterator(store)) {
        (void)entry;
        ++entries;
    }
    CHECK(entries == 2);
}

void testManifestText(const std::filesystem::path &) {
    OfficialLayerManifest manifest{"patch-1.2",
                                   ContentKind::kOfficialPatch,
                                   "1.0",
                                   "1.2",
                                   {{"a b.pk3", 3, digest("abc")}},
                                   {"old/"},
                                   {{"x y.cfg", "z.cfg"}},
                                   {{"sp-game", "game x86.dll"}}};
    const std::string text = encodeOfficialLayerManifest(manifest);
    CHECK(text == "reluva-official-layer 1\nid patch-1.2\nkind patch\nsource 1.0\nresult 1.2\nfile 3 " + digest("abc") +
                      " a b.pk3\ndelete old/\nrename x y.cfg\tz.cfg\nexecutable sp-game game x86.dll\n");
    OfficialLayerManifest decoded;
    CHECK(!decodeOfficialLayerManifest(text, decoded) && decoded == manifest);
    OfficialLayerManifest untouched = manifest;
    const auto refused = [&](const std::string &bad) {
        return fails(decodeOfficialLayerManifest(bad, untouched)) && untouched == manifest;
    };
    CHECK(refused("reluva-official-layer 2\n" + text.substr(text.find('\n') + 1)));
    CHECK(refused(text + "unknown line\n"));
    CHECK(refused(text + "id again\n"));
    CHECK(refused(text.substr(0, text.size() - 1)));
    std::string reordered = text;
    reordered.replace(reordered.find("kind patch\nsource 1.0"), 21, "source 1.0\nkind patch");
    CHECK(refused(reordered));
    std::string badSize = text;
    badSize.replace(badSize.find("file 3"), 6, "file 03");
    CHECK(refused(badSize));
    std::string badDigest = text;
    badDigest.replace(badDigest.find(digest("abc")), 1, "G");
    CHECK(refused(badDigest));
    CHECK(refused("reluva-official-layer 1\nid x\nkind mod\nresult 1\n"));
    // Files out of order, or one twice in another case.
    const auto file = [&](const std::string &name) { return "file 3 " + digest("abc") + " " + name + "\n"; };
    const std::string head = "reluva-official-layer 1\nid p\nkind patch\nsource 1\nresult 2\n";
    OfficialLayerManifest two;
    CHECK(!decodeOfficialLayerManifest(head + file("a.pk3") + file("b.pk3"), two) && two.files.size() == 2);
    CHECK(refused(head + file("b.pk3") + file("a.pk3")));
    CHECK(refused(head + file("a.pk3") + file("A.PK3")));
    CHECK(refused(head + "file 99999999999999999999 " + digest("abc") + " a.pk3\n"));
}

// A layer of `kind` from `source` to `result`, with one file.
OfficialLayerPlan layerPlan(std::string id, ContentKind kind, std::string source, std::string result) {
    OfficialLayerPlan plan;
    plan.id = std::move(id);
    plan.kind = kind;
    plan.sourceRelease = std::move(source);
    plan.resultRelease = std::move(result);
    plan.files = {text(plan.id + ".pk3", plan.id)};
    return plan;
}

void testGameLayers(const std::filesystem::path &tmp) {
    const auto store = tmp / "official";
    OfficialLayerManifest manifest;
    OfficialLayerManifest patch;
    CHECK(!storeOfficialLayer(store, layerPlan("patch", ContentKind::kOfficialPatch, "1.0", "1.2"), patch));
    CHECK(!storeOfficialLayer(store, layerPlan("expansion", ContentKind::kOfficialExpansion, "1.2", "1.2x"), manifest));
    CHECK(!storeOfficialLayer(store, layerPlan("damaged", ContentKind::kOfficialPatch, "1.0", "1.1"), manifest));
    writeText(officialLayerFiles(store, "damaged") / "damaged.pk3", "changed size");
    CHECK(!storeOfficialLayer(store, layerPlan("base", ContentKind::kBase, "", "1.0"), manifest));
    CHECK(!storeOfficialLayer(store, layerPlan("bonus", ContentKind::kOfficialBonus, "1.2", "1.2b"), manifest));
    // Read in id order, so this one would close a loop with "patch".
    CHECK(!storeOfficialLayer(store, layerPlan("rollback", ContentKind::kOfficialPatch, "1.2", "1.0"), manifest));
    CHECK(!storeOfficialLayer(store, layerPlan("known", ContentKind::kOfficialPatch, "1.0", "1.3"), manifest));

    // The game as its engine knows it: release 1.0, with one layer of its own.
    auto game = baseContentGame("idtech3", "stvef", "install", {true, true});
    game.release = "1.0";
    game.graph.releases = {{"1.0", {}, {}, {}}, {"other", {}, {}, {}}};
    game.evidence.baseRelease = "1.0";
    OfficialContent known;
    known.id = "known";
    known.sourceRelease = "1.0";
    known.resultRelease = "other";
    game.graph.transitions = {known};
    game.evidence.layerTokens = {{"known", "engine-token"}};

    auto withLayers = game;
    std::vector<OfficialLayerProblem> problems{{"earlier", "kept"}};
    CHECK(!addOfficialLayers(store, withLayers, problems));
    std::vector<std::string> left;
    for (const auto &problem : problems)
        left.push_back(problem.id);
    CHECK((left == std::vector<std::string>{"earlier", "base", "bonus", "damaged", "known", "rollback"}));
    CHECK(problems.size() == 6 && problems[2].reason == "Only patches and expansions can be chosen in a profile" &&
          problems[4].reason == "The game already has a layer by this id");
    CHECK(withLayers.graph.transitions.size() == 3 && withLayers.graph.transitions[1].id == "expansion" &&
          withLayers.graph.transitions[2].id == "patch");
    CHECK(withLayers.graph.transitions[2] == officialContentFromLayer(store, patch));
    CHECK(withLayers.evidence.layerTokens.at("patch") == officialLayerToken(patch) &&
          withLayers.evidence.layerTokens.at("known") == "engine-token" && withLayers.evidence.layerTokens.size() == 3);
    CHECK(withLayers.graph.releases.size() == 4 && withLayers.release == "1.0");

    // Each release the layers make, the fewest layers to it.
    std::vector<OfficialReleaseChoice> choices;
    CHECK(!officialReleaseChoices(withLayers, choices));
    CHECK((choices == std::vector<OfficialReleaseChoice>{
                          {"1.0", {}}, {"1.2", {"patch"}}, {"1.2x", {"patch", "expansion"}}, {"other", {"known"}}}));
    // One whose layer isn't there isn't offered.
    auto missing = withLayers;
    missing.evidence.layerTokens.erase("patch");
    CHECK(!officialReleaseChoices(missing, choices));
    CHECK((choices == std::vector<OfficialReleaseChoice>{{"1.0", {}}, {"other", {"known"}}}));

    // The release a profile's choice plays.
    ContentProfile profile;
    CHECK(contentChoiceRelease(withLayers, profile) == "1.0");
    profile.officialContent = {"patch", "expansion"};
    CHECK(contentChoiceRelease(withLayers, profile) == "1.2x");
    profile.officialContent = {"patch", "gone"};
    CHECK(contentChoiceRelease(withLayers, profile).empty());

    // No store adds nothing, and a store that can't be listed fails.
    auto unchanged = game;
    problems.clear();
    CHECK(!addOfficialLayers(tmp / "none", unchanged, problems) && unchanged == game && problems.empty());
    writeText(tmp / "file", "not a folder");
    CHECK(addOfficialLayers(tmp / "file", unchanged, problems) && unchanged == game);
}

void testSplit(const std::filesystem::path &tmp) {
    const auto store = tmp / "official";
    const auto game = tmp / "game";
    writeText(game / "baseEF" / "pak0.pk3", "pak zero");
    writeText(game / "baseEF" / "pak1.pk3", "pak one");
    writeText(game / "efgamex86.dll", "patched code");
    writeText(game / "expansion" / "efgamex86.dll", "expansion code");
    writeText(game / "expansion" / "readme.txt", "kept");
    writeText(game / "baseEF" / "pak3.pk3", "pak three");

    OfficialLayerSplit patch;
    patch.plan.id = "patch-1.2";
    patch.plan.kind = ContentKind::kOfficialPatch;
    patch.plan.sourceRelease = "1.0";
    patch.plan.resultRelease = "1.2";
    patch.plan.executables = {{"sp-game", "efgamex86.dll"}};
    patch.files = {{"baseEF/pak1.pk3", game / "baseEF" / "pak1.pk3"}, {"efgamex86.dll", game / "efgamex86.dll"}};
    OfficialLayerSplit expansion;
    expansion.plan.id = "expansion";
    expansion.plan.kind = ContentKind::kOfficialExpansion;
    expansion.plan.sourceRelease = "1.2";
    expansion.plan.resultRelease = "1.2x";
    expansion.files = {{"baseEF/pak3.pk3", game / "baseEF" / "pak3.pk3"},
                       {"efgamex86.dll", game / "expansion" / "efgamex86.dll"}};

    // A layer that can't be stored leaves every file where it was, the
    // layers stored before it included.
    auto missing = expansion;
    missing.files.push_back({"baseEF/gone.pk3", game / "baseEF" / "gone.pk3"});
    std::vector<OfficialLayerManifest> out{OfficialLayerManifest{}};
    CHECK(fails(splitOfficialLayers(store, {patch, missing}, out)) && out.size() == 1);
    CHECK(std::filesystem::exists(game / "baseEF" / "pak1.pk3") && std::filesystem::exists(game / "efgamex86.dll") &&
          std::filesystem::exists(game / "baseEF" / "pak3.pk3"));
    std::vector<std::string> ids;
    CHECK(!listOfficialLayers(store, ids) && (ids == std::vector<std::string>{"patch-1.2"}));

    // Files a plan already names aren't taken.
    auto named = patch;
    named.plan.id = "named";
    named.plan.files = {text("extra.txt", "extra")};
    CHECK(fails(splitOfficialLayers(store, {named}, out)) && std::filesystem::exists(game / "efgamex86.dll"));
    CHECK(!listOfficialLayers(store, ids) && ids.size() == 1);

    // Tried again: the stored layer is kept, and the files leave the folder.
    CHECK(!splitOfficialLayers(store, {patch, expansion}, out));
    CHECK(out.size() == 2 && out[0].id == "patch-1.2" && out[1].id == "expansion");
    if (out.size() == 2) {
        CHECK(out[0].files.size() == 2 && out[0].files[1].sha256 == digest("patched code"));
        CHECK(out[1].files.size() == 2 && out[1].files[1].sha256 == digest("expansion code"));
        CHECK(out[0].executables.at("sp-game") == "efgamex86.dll");
    }
    CHECK(!listOfficialLayers(store, ids) && (ids == std::vector<std::string>{"expansion", "patch-1.2"}));
    CHECK(!std::filesystem::exists(game / "baseEF" / "pak1.pk3") && !std::filesystem::exists(game / "efgamex86.dll") &&
          !std::filesystem::exists(game / "baseEF" / "pak3.pk3") &&
          !std::filesystem::exists(game / "expansion" / "efgamex86.dll"));
    // Folders with something else left in them stay.
    CHECK(std::filesystem::exists(game / "baseEF" / "pak0.pk3") &&
          std::filesystem::exists(game / "expansion" / "readme.txt"));

    // A file's own folder goes once empty, but not the one above it.
    writeText(game / "extras" / "code" / "efuix86.dll", "ui code");
    OfficialLayerSplit ui;
    ui.plan.id = "ui";
    ui.plan.kind = ContentKind::kOfficialPatch;
    ui.plan.sourceRelease = "1.2";
    ui.plan.resultRelease = "1.2u";
    ui.files = {{"efuix86.dll", game / "extras" / "code" / "efuix86.dll"}};
    CHECK(!splitOfficialLayers(store, {ui}, out) && out.size() == 1);
    CHECK(!std::filesystem::exists(game / "extras" / "code") && std::filesystem::is_directory(game / "extras"));
}

// A file made from the one below and a difference: "0123" of the base,
// then "wxyz".
void testDelta(const std::filesystem::path &tmp) {
    const auto store = tmp / "official";
    const std::string base = "0123456789abcdef";
    writeText(tmp / "install" / "data.bin", base);
    const std::string delta("\xd6\xc3\xc4\x00\x00\x01\x10\x00\x0c\x08\x00\x04\x02\x01wxyz\x14\x05\x00", 21);
    writeText(tmp / "patch" / "data.vcdiff", delta);
    OfficialDeltaFile file;
    file.name = "data.bin";
    file.base = tmp / "install" / "data.bin";
    file.baseSha256 = digest(base);
    file.delta = tmp / "patch" / "data.vcdiff";
    file.sha256 = digest("0123wxyz");

    auto plan = layerPlan("patch", ContentKind::kOfficialPatch, "1.0", "1.1");
    const auto planWith = [&](const OfficialDeltaFile &made) {
        auto withDelta = plan;
        withDelta.files = {officialDeltaSource(made)};
        return withDelta;
    };
    OfficialLayerManifest manifest;
    std::vector<std::string> ids;
    // Not the base it was made from, no base digest, a result that isn't
    // the one known, or a broken difference: nothing is stored.
    auto other = file;
    other.baseSha256 = digest("another base");
    CHECK(fails(storeOfficialLayer(store, planWith(other), manifest)));
    other.baseSha256.clear();
    CHECK(fails(storeOfficialLayer(store, planWith(other), manifest)));
    other = file;
    other.sha256 = digest("0123wxy!");
    CHECK(fails(storeOfficialLayer(store, planWith(other), manifest)));
    other = file;
    other.delta = tmp / "install" / "data.bin";
    CHECK(fails(storeOfficialLayer(store, planWith(other), manifest)));
    other = file;
    other.limits.window = 7;
    CHECK(fails(storeOfficialLayer(store, planWith(other), manifest)));
    CHECK(!listOfficialLayers(store, ids) && ids.empty());

    CHECK(!storeOfficialLayer(store, planWith(file), manifest));
    CHECK(manifest.files.size() == 1 && manifest.files[0].name == "data.bin" && manifest.files[0].size == 8 &&
          manifest.files[0].sha256 == digest("0123wxyz"));
    std::ifstream in(officialLayerFiles(store, "patch") / "data.bin", std::ios::binary);
    std::string made((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(made == "0123wxyz");
    // Without a known result, the layer seals what it made.
    other = file;
    other.sha256.reset();
    plan.id = "unknown";
    CHECK(!storeOfficialLayer(store, planWith(other), manifest) && manifest.files[0].sha256 == digest("0123wxyz"));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_official", {
                                                                            {"store", testStore},
                                                                            {"check", testCheck},
                                                                            {"refused plans", testRefusedPlans},
                                                                            {"manifest text", testManifestText},
                                                                            {"game layers", testGameLayers},
                                                                            {"split", testSplit},
                                                                            {"delta", testDelta},
                                                                        });
