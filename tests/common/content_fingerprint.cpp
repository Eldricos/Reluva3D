// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_fingerprint.h"

#include "common/content_code.h"
#include "common/content_official.h"
#include "common/content_search.h"

#include "tests/support/content_fixture.h"

#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::test;

namespace {

ContentFingerprint fingerprint(const ContentSession &session) {
    ContentFingerprint out;
    CHECK(succeeded(fingerprintContentSession(session, out)));
    return out;
}

std::vector<std::string> roles(const ContentFingerprint &fp) {
    std::vector<std::string> out;
    for (const auto &part : fp.parts)
        out.push_back(part.role);
    return out;
}

void testMods(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp / "one");
    const auto session = fixture.start();
    if (!session)
        return;
    const auto first = fingerprint(*session);
    CHECK(first.digest.size() == 64 && first == fingerprint(*session));
    CHECK((roles(first) == std::vector<std::string>{"mod", "mod"}));
    CHECK(first.parts.size() == 2 && first.parts[0].label == "Alpha" && first.parts[1].label == "Beta");

    // Another machine's copies, under other paths and local IDs, are the same.
    ContentFixture other(tmp / "two");
    const auto theirs = other.start();
    CHECK(theirs && fingerprint(*theirs) == first);

    // So is the same played without a profile.
    ContentFingerprint plain;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", {},
                                           {{"Alpha", ContentKind::kCommunityOverlay, fixture.mods / "alpha"},
                                            {"Beta", ContentKind::kCommunityOverlay, fixture.mods / "beta"}},
                                           plain)));
    CHECK(plain == first);
    // But not under another engine or game, or as another kind of mod.
    ContentFingerprint elsewhere;
    CHECK(succeeded(fingerprintGameContent("nfs", "stvef", {}, {}, elsewhere)));
    ContentFingerprint none;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", {}, {}, none)));
    ContentFingerprint game;
    CHECK(succeeded(fingerprintGameContent("idtech3", "nfs3", {}, {}, game)));
    CHECK(elsewhere.digest != none.digest && game.digest != none.digest && none.parts.empty());
    ContentFingerprint native;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", {},
                                           {{"Alpha", ContentKind::kNativeMod, fixture.mods / "alpha"},
                                            {"Beta", ContentKind::kCommunityOverlay, fixture.mods / "beta"}},
                                           native)));
    CHECK(native.digest != first.digest && native.parts[0].digest != first.parts[0].digest &&
          native.parts[1] == first.parts[1]);

    // The manifest isn't played, so a new description changes nothing.
    writeFile(other.mods / "beta" / "reluva.mod.ini", "[mod]\nschema=1\nname=Beta\ndescription=More\n");
    CHECK(fingerprint(*theirs) == first);
    // A file's bytes, its name, a new file and the order each do.
    writeFile(other.mods / "beta" / "Asset", "betb");
    auto changed = fingerprint(*theirs);
    CHECK(changed.digest != first.digest && changed.parts[0] == first.parts[0] &&
          changed.parts[1].digest != first.parts[1].digest);
    writeFile(other.mods / "beta" / "Asset", "beta");
    std::filesystem::rename(other.mods / "beta" / "Asset", other.mods / "beta" / "Asset2");
    CHECK(fingerprint(*theirs).digest != first.digest);
    std::filesystem::rename(other.mods / "beta" / "Asset2", other.mods / "beta" / "Asset");
    writeFile(other.mods / "beta" / "more", "");
    CHECK(fingerprint(*theirs).digest != first.digest);
    std::filesystem::remove(other.mods / "beta" / "more");
    CHECK(fingerprint(*theirs) == first);
    CHECK(succeeded(other.manager.move(other.profile, other.beta, -1)));
    const auto swapped = other.start();
    CHECK(swapped && fingerprint(*swapped).digest != first.digest);

    // Reading is bounded: too little budget fails, leaving out as it was.
    ContentFingerprint kept = first;
    CHECK(fingerprintContentSession(*session, kept, {1024, 7}) && kept == first);
    CHECK(fingerprintContentSession(*session, kept, {0, 1024}) && kept == first);
    CHECK(fingerprintContentSession(*session, kept, {1024, 13}) && kept == first);
    CHECK(succeeded(fingerprintContentSession(*session, kept, {1, 14})) && kept == first);
    // A mod that can't be read fails it.
    std::filesystem::remove_all(fixture.mods / "beta");
    CHECK(fingerprintContentSession(*session, kept) && kept == first);
}

OfficialLayerManifest storeLayer(const std::filesystem::path &store, const std::string &id, const std::string &text) {
    OfficialLayerPlan plan;
    plan.id = id;
    plan.sourceRelease = std::string(kBaseContentRelease);
    plan.resultRelease = "1.1";
    plan.deletions = {"only-base"};
    plan.files = {{"patch-only", [text](const std::filesystem::path &to) {
                       writeFile(to, text);
                       return Error::success();
                   }}};
    OfficialLayerManifest manifest;
    CHECK(succeeded(storeOfficialLayer(store, plan, manifest)));
    return manifest;
}

void testOfficial(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp / "one");
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.alpha, false)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.beta, false)));
    const auto store = fixture.manager.officialStore();
    storeLayer(store, "patch", "patch");
    const auto game = baseContentGame("idtech3", "stvef", "install", {true, true});
    const auto session = fixture.startGame(game, {"patch"});
    if (!session)
        return;
    const auto first = fingerprint(*session);
    CHECK((roles(first) == std::vector<std::string>{"official"}) && first.parts[0].label == "patch");

    // The store's name for the layer is only its own.
    ContentFixture other(tmp / "two");
    CHECK(succeeded(other.manager.setEnabled(other.profile, other.alpha, false)));
    CHECK(succeeded(other.manager.setEnabled(other.profile, other.beta, false)));
    storeLayer(other.manager.officialStore(), "named-otherwise", "patch");
    const auto theirs = other.startGame(game, {"named-otherwise"});
    const auto same = theirs ? fingerprint(*theirs) : ContentFingerprint{};
    CHECK(same.digest == first.digest && same.parts.size() == 1 && same.parts[0].label == "named-otherwise");
    // One with other bytes in a file of the same size isn't.
    ContentFixture third(tmp / "three");
    CHECK(succeeded(third.manager.setEnabled(third.profile, third.alpha, false)));
    CHECK(succeeded(third.manager.setEnabled(third.profile, third.beta, false)));
    storeLayer(third.manager.officialStore(), "patch", "PATCH");
    const auto changed = third.startGame(game, {"patch"});
    CHECK(changed && fingerprint(*changed).digest != first.digest);

    // Played without a profile, the same layers give the same fingerprint.
    ContentFingerprint plain;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", session->plan().officialContent(), {}, plain)));
    CHECK(plain == first);

    // A layer not from a store counts by its files, and what it changes.
    OfficialContent loose = session->plan().officialContent()[0];
    loose.folder = tmp / "loose";
    writeFile(loose.folder / "patch-only", "patch");
    ContentFingerprint byFiles;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", {loose}, {}, byFiles)));
    CHECK(byFiles.digest != first.digest);
    auto renamed = loose;
    renamed.renames["asset"] = "asset2";
    ContentFingerprint byRenames;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", {renamed}, {}, byRenames)));
    CHECK(byRenames.digest != byFiles.digest);
    auto run = loose;
    run.executables["sp-game"] = "patch-only";
    ContentFingerprint byRun;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", {run}, {}, byRun)));
    CHECK(byRun.digest != byFiles.digest);
    auto deleting = loose;
    deleting.deletions.insert("asset");
    ContentFingerprint byDeletions;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", {deleting}, {}, byDeletions)));
    CHECK(byDeletions.digest != byFiles.digest);
    auto other11 = loose;
    other11.resultRelease = "1.2";
    ContentFingerprint byRelease;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", {other11}, {}, byRelease)));
    CHECK(byRelease.digest != byFiles.digest);
    // The same counts with other names differ too.
    auto otherRename = renamed;
    otherRename.renames = {{"asset", "asset3"}};
    ContentFingerprint byRenameTarget;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", {otherRename}, {}, byRenameTarget)));
    auto otherSource = renamed;
    otherSource.renames = {{"only-base", "asset2"}};
    ContentFingerprint byRenameSource;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", {otherSource}, {}, byRenameSource)));
    CHECK(byRenameTarget.digest != byRenames.digest && byRenameSource.digest != byRenames.digest);
    auto otherRole = run;
    otherRole.executables = {{"mp-game", "patch-only"}};
    ContentFingerprint byRole;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", {otherRole}, {}, byRole)));
    CHECK(byRole.digest != byRun.digest);
    auto otherDeletion = loose;
    otherDeletion.deletions = {"asset"};
    ContentFingerprint byDeletion;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", {otherDeletion}, {}, byDeletion)));
    CHECK(byDeletion.digest != byFiles.digest);
    auto fromElsewhere = loose;
    fromElsewhere.sourceRelease = "1.0";
    ContentFingerprint bySource;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", {fromElsewhere}, {}, bySource)));
    CHECK(bySource.digest != byFiles.digest);
    auto empty = loose;
    empty.folder.clear();
    ContentFingerprint byNothing;
    CHECK(succeeded(fingerprintGameContent("idtech3", "stvef", {empty}, {}, byNothing)));
    CHECK(byNothing.digest != byFiles.digest);

    // A stored layer whose file changed size fails, rather than being taken for another.
    writeFile(officialLayerFiles(store, "patch") / "patch-only", "patched");
    ContentFingerprint kept;
    CHECK(fingerprintContentSession(*session, kept) && kept.digest.empty());
    // One the same size but other bytes is the store's own check's (kHashes) to find.
    writeFile(officialLayerFiles(store, "patch") / "patch-only", "PATCH");
    CHECK(fingerprint(*session) == first);
}

void testChoices(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    const auto plain = fixture.start();
    if (!plain)
        return;
    const auto before = fingerprint(*plain);
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "asset", fixture.alpha)));
    const auto chosen = fixture.start();
    const auto withChoice = chosen ? fingerprint(*chosen) : ContentFingerprint{};
    CHECK((roles(withChoice) == std::vector<std::string>{"mod", "mod", "choices"}));
    CHECK(withChoice.digest != before.digest);
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "asset", "")));
    const auto release = fixture.start();
    CHECK(release && fingerprint(*release).digest != withChoice.digest &&
          fingerprint(*release).digest != before.digest);
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "asset", fixture.beta)));
    const auto beta = fixture.start();
    CHECK(beta && fingerprint(*beta).digest != withChoice.digest);

    // A native mod not selected supplies nothing, so its choice is none.
    CHECK(succeeded(fixture.manager.unchooseResource(fixture.profile, "asset")));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    const auto unselected = fixture.start();
    const auto withNative = unselected ? fingerprint(*unselected) : ContentFingerprint{};
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "asset", fixture.campaign)));
    const auto unmounted = fixture.start();
    CHECK(unmounted && fingerprint(*unmounted) == withNative && withNative == before);
}

// A fixture with the mod "Coded" holding `files` (name, bytes) enabled on
// top, started, and its code approved; null if it can't be.
struct CodeSession {
    ContentFixture fixture;
    std::shared_ptr<const ContentSession> unapproved;
    ContentSession approved;

    CodeSession(const std::filesystem::path &tmp, const std::vector<std::pair<std::string, std::string>> &files)
        : fixture(tmp) {
        writeFile(fixture.mods / "coded" / "reluva.mod.ini", "[mod]\nschema=1\nname=Coded\nversion=1.2\n");
        for (const auto &[name, bytes] : files)
            writeFile(fixture.mods / "coded" / name, bytes);
        std::string coded;
        CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "coded", coded)));
        CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, coded, true)));
        unapproved = fixture.start({true, true}, {std::string(kContentCodeCapability)});
        if (!unapproved)
            return;
        ContentCodeReview review;
        const auto isCode = [](std::string_view name) { return name.starts_with("vm/"); };
        CHECK(succeeded(reviewContentCode(*unapproved, openLooseContentLayer, isCode, review)));
        CHECK(succeeded(approveContentCode(review, *unapproved, approved)));
    }
};

void testCode(const std::filesystem::path &tmp) {
    CodeSession one(tmp / "one", {{"vm/game.qvm", "approved code"}});
    if (!one.unapproved)
        return;
    CHECK(one.approved.approvedCodeDigests().size() == 1);
    const auto ran = fingerprint(one.approved);
    CHECK((roles(ran) == std::vector<std::string>{"mod", "mod", "mod", "code"}));
    CHECK(ran.digest != fingerprint(*one.unapproved).digest);
    // What was approved counts, not what the file holds now.
    writeFile(one.fixture.mods / "coded" / "vm" / "game.qvm", "other code!!!");
    const auto later = fingerprint(one.approved);
    CHECK(later.parts.size() == 4 && later.parts[3] == ran.parts[3]);

    // Other code approved is another part.
    CodeSession other(tmp / "two", {{"vm/game.qvm", "approved kode"}});
    const auto otherRan = fingerprint(other.approved);
    CHECK(otherRan.parts.size() == 4 && otherRan.parts[3].digest != ran.parts[3].digest);
    // The bytes approved count, not the names they were found under
    // (the mod's own part tells those apart).
    CodeSession ab(tmp / "ab", {{"vm/a.qvm", "first"}, {"vm/b.qvm", "second"}});
    CodeSession ba(tmp / "ba", {{"vm/a.qvm", "second"}, {"vm/b.qvm", "first"}});
    const auto abRan = fingerprint(ab.approved);
    const auto baRan = fingerprint(ba.approved);
    CHECK(abRan.parts.size() == 4 && baRan.parts.size() == 4 && abRan.parts[3] == baRan.parts[3] &&
          abRan.parts[2].digest != baRan.parts[2].digest);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_fingerprint", {
                                                                               {"mods", testMods},
                                                                               {"official", testOfficial},
                                                                               {"choices", testChoices},
                                                                               {"code", testCode},
                                                                           });
