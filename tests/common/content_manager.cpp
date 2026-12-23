// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_manager.h"

#include "tests/support/test.h"

#include <cstdio>
#include <fstream>
#include <map>

using namespace reluva;

namespace {

// A failed operation's message, so a failure on another platform says why.
bool ok(const Error &error) {
    if (error)
        std::fprintf(stderr, "  error: %s\n", error.message.c_str());
    return !error;
}

struct Fixture {
    std::filesystem::path data;
    std::filesystem::path main;
    std::filesystem::path game;
    std::filesystem::path mods;
    ContentStorageRoots roots;

    explicit Fixture(const std::filesystem::path &tmp)
        : data(tmp / "data"), main(tmp / "data" / "reluva.ini"), game(tmp / "game"), mods(tmp / "mods"),
          roots{data, data, data, data} {
        std::filesystem::create_directories(data);
        std::filesystem::create_directories(game);
        std::filesystem::create_directories(mods / "alpha");
        std::filesystem::create_directories(mods / "campaign");
        std::ofstream(mods / "alpha" / "asset") << "alpha";
        std::ofstream(mods / "alpha" / "reluva.mod.ini") << "[mod]\nschema=1\nname=Alpha\nversion=1\n";
        std::ofstream(mods / "campaign" / "reluva.mod.ini") << "[mod]\nschema=1\nname=Campaign\ntype=native\n";
        // The launcher writes reluva.ini the ordinary way.
        Config config;
        CHECK(!config.load(main));
        config.set("Elite Force", "engine", "idtech3");
        config.set("Elite Force", "gameid", "stvef");
        config.set("Elite Force", "path", game.string());
        CHECK(!config.save());
    }

    Error open(ContentManager &manager) const { return manager.open(roots, main, "Elite Force", "stvef", game); }
};

void testProfiles(const std::filesystem::path &tmp) {
    Fixture fixture(tmp);
    ContentManager manager;
    CHECK(manager.open(fixture.roots, fixture.main, "Missing", "stvef", fixture.game));
    CHECK(manager.open(fixture.roots, fixture.main, "Elite Force", "Bad Id", fixture.game));
    CHECK(!fixture.open(manager));
    CHECK(manager.mods().empty() && manager.profiles().empty());
    CHECK(manager.selection().state == ContentSelectionState::kFirstRun);

    std::string alpha;
    std::string campaign;
    CHECK(ok(manager.addModFolder(fixture.mods / "alpha", alpha)));
    CHECK(ok(manager.addModFolder(fixture.mods / "campaign", campaign)));
    std::string again;
    CHECK(!manager.addModFolder(fixture.mods / "alpha", again) && again == alpha);
    CHECK(manager.mods().size() == 2);
    const auto *mod = manager.findMod(alpha);
    CHECK(mod && mod->metadataUsable && mod->observed.name == "Alpha" && mod->observed.version == "1");
    mod = manager.findMod(campaign);
    CHECK(mod && mod->observed.kind == ContentKind::kNativeMod);

    std::string profile;
    CHECK(ok(manager.createProfile("Main", profile)));
    if (!manager.findProfile(profile))
        return;
    CHECK(manager.profiles().size() == 1 && manager.findProfile(profile));
    CHECK(ok(manager.setEnabled(profile, alpha, true)));
    CHECK(ok(manager.setEnabled(profile, campaign, true)));
    CHECK(manager.setEnabled(profile, "0123456789abcdef0123456789abcdef", true));
    auto choices = manager.findProfile(profile)->choices;
    CHECK((choices.enabledMods == std::vector<std::string>{alpha, campaign}));
    CHECK(ok(manager.move(profile, alpha, 5)));
    CHECK((manager.findProfile(profile)->choices.enabledMods == std::vector<std::string>{campaign, alpha}));
    CHECK(ok(manager.move(profile, alpha, -1)));
    CHECK((manager.findProfile(profile)->choices.enabledMods == std::vector<std::string>{alpha, campaign}));
    CHECK(manager.setNative(profile, alpha));
    CHECK(ok(manager.setNative(profile, campaign)));
    CHECK(manager.findProfile(profile)->choices.nativeMod == campaign);
    CHECK(ok(manager.setEnabled(profile, campaign, false)));
    choices = manager.findProfile(profile)->choices;
    CHECK(choices.nativeMod.empty() && (choices.enabledMods == std::vector<std::string>{alpha}));
    CHECK(manager.setNative(profile, campaign));
    CHECK(manager.move(profile, campaign, 1));

    std::ofstream(fixture.mods / "campaign" / "asset") << "campaign";
    std::ofstream(fixture.mods / "campaign" / "only") << "campaign";
    CHECK(ok(manager.setEnabled(profile, campaign, true)));
    std::vector<ContentConflict> conflicts;
    CHECK(ok(manager.conflicts(profile, conflicts)));
    CHECK(conflicts.size() == 1);
    if (conflicts.size() == 1)
        CHECK(conflicts[0].name == "asset" && conflicts[0].layers.size() == 2 &&
              conflicts[0].layers[1].id == "mod:" + campaign);
    CHECK(ok(manager.setEnabled(profile, campaign, false)));
    CHECK(ok(manager.conflicts(profile, conflicts)) && conflicts.empty());

    CHECK(ok(manager.select(profile)));
    CHECK(manager.selection().state == ContentSelectionState::kSelected);
    CHECK(manager.selection().profile.profileId == profile);
    CHECK(manager.retireProfile(profile));
    std::string copy;
    CHECK(ok(manager.duplicateProfile(profile, "Copy", copy)));
    CHECK(ok(manager.renameProfile(copy, "Renamed")));
    CHECK(manager.findProfile(copy) && manager.findProfile(copy)->name == "Renamed");
    CHECK(manager.findProfile(copy)->choices.enabledMods == manager.findProfile(profile)->choices.enabledMods);
    CHECK(ok(manager.select("")));
    CHECK(manager.selection().state == ContentSelectionState::kExplicitVanilla);
    CHECK(ok(manager.retireProfile(profile)));
    CHECK(!manager.findProfile(profile));
    CHECK(manager.profiles().size() == 2);

    // A mod a profile names, even a retired one or a profile's kept
    // previous version, stays registered.
    CHECK(manager.removeMod(alpha));
    CHECK(manager.removeMod(campaign));
    CHECK(manager.findMod(alpha) && manager.findMod(campaign));
    std::filesystem::create_directories(fixture.mods / "unused");
    std::string unused;
    CHECK(ok(manager.addModFolder(fixture.mods / "unused", unused)));
    CHECK(manager.mods().size() == 3);
    CHECK(ok(manager.removeMod(unused)));
    CHECK(!manager.findMod(unused) && manager.mods().size() == 2);
    CHECK(std::filesystem::exists(fixture.mods / "unused"));
    CHECK(manager.removeMod(unused));

    // The mod sources are never written.
    std::ifstream in(fixture.mods / "alpha" / "asset");
    std::string bytes;
    in >> bytes;
    CHECK(bytes == "alpha");
}

void testLauncherConfig(const std::filesystem::path &tmp) {
    Fixture fixture(tmp);
    // The launcher's own copy, loaded before any managed change.
    Config launcher;
    CHECK(!launcher.load(fixture.main));
    ContentManager manager;
    CHECK(!fixture.open(manager));
    std::string profile;
    CHECK(ok(manager.createProfile("Main", profile)));
    if (!manager.findProfile(profile))
        return;
    CHECK(ok(manager.select(profile)));
    manager.syncTo(launcher);
    CHECK(!launcher.get("Elite Force", "content.target_id").empty());
    CHECK(launcher.get("Elite Force", "content.active_profile") == profile);
    launcher.set(Config::kGlobalSection, "last_target", "Elite Force");
    CHECK(!launcher.save());

    // A later managed change still works after the ordinary save.
    CHECK(ok(manager.refresh()));
    CHECK(manager.selection().profile.profileId == profile);
    CHECK(ok(manager.select("")));
    manager.syncTo(launcher);
    CHECK(launcher.has("Elite Force", "content.active_profile"));
    CHECK(launcher.get("Elite Force", "content.active_profile").empty());
    CHECK(!launcher.save());
    CHECK(ok(manager.refresh()));
    CHECK(manager.selection().state == ContentSelectionState::kExplicitVanilla);
    Config reloaded;
    CHECK(!reloaded.load(fixture.main));
    CHECK(reloaded.get(Config::kGlobalSection, "last_target") == "Elite Force");

    // Without the sync, the ordinary save is refused, as the file changed
    // since it was read, and the selection stands.
    Config stale;
    CHECK(!stale.load(fixture.main));
    CHECK(ok(manager.select(profile)));
    CHECK(stale.save());
    CHECK(ok(manager.refresh()));
    CHECK(manager.selection().state == ContentSelectionState::kSelected);
    manager.syncTo(stale);
    CHECK(!stale.save());
}

void testReviewAndRelocate(const std::filesystem::path &tmp) {
    Fixture fixture(tmp);
    const auto base = fixture.mods / "base";
    const auto addon = fixture.mods / "addon";
    std::filesystem::create_directories(base);
    std::filesystem::create_directories(addon);
    std::ofstream(base / "reluva.mod.ini") << "[mod]\nschema=1\nid=base-pack\nname=Base\nversion=1\n";
    std::ofstream(addon / "reluva.mod.ini") << "[mod]\nschema=1\nid=addon\nname=Addon\n\n"
                                               "[dependencies]\nrequired=base-pack\n\n[versions]\nbase-pack=>=2\n";
    ContentManager manager;
    CHECK(!fixture.open(manager));
    std::string baseId;
    std::string addonId;
    std::string campaign;
    CHECK(ok(manager.addModFolder(base, baseId)));
    CHECK(ok(manager.addModFolder(addon, addonId)));
    CHECK(ok(manager.addModFolder(fixture.mods / "campaign", campaign)));
    std::string profile;
    CHECK(ok(manager.createProfile("Main", profile)));
    if (!manager.findProfile(profile))
        return;
    CHECK(manager.review(profile).state == RegisteredResolutionState::kReady);

    // The requirement is missing until its package is enabled.
    CHECK(ok(manager.setEnabled(profile, addonId, true)));
    auto review = manager.review(profile);
    CHECK(review.state == RegisteredResolutionState::kBlocked);
    CHECK(review.failure.code == RegisteredFailureCode::kMissingRequiredPackage);

    // The native mod sits between the two and is neither reviewed nor moved.
    CHECK(ok(manager.setEnabled(profile, campaign, true)));
    CHECK(ok(manager.setEnabled(profile, baseId, true)));
    review = manager.review(profile);
    CHECK(review.state == RegisteredResolutionState::kReviewRequired && review.orderChanged);
    CHECK((review.order == std::vector<std::string>{baseId, addonId}));
    CHECK(review.advice.versions.size() == 1);
    if (review.advice.versions.size() == 1)
        CHECK(review.advice.versions[0].match == ModVersionMatch::kMismatch);
    CHECK(manager.applyOrder(profile, {baseId}));
    CHECK(manager.applyOrder(profile, {baseId, campaign}));
    CHECK(ok(manager.applyOrder(profile, review.order)));
    CHECK((manager.findProfile(profile)->choices.enabledMods == std::vector<std::string>{baseId, campaign, addonId}));
    CHECK(!manager.review(profile).orderChanged);

    // A moved folder keeps its identity, and the profile still names it.
    CHECK(manager.relocateMod(baseId, fixture.mods / "alpha"));
    const auto moved = fixture.mods / "moved";
    std::filesystem::rename(base, moved);
    CHECK(ok(manager.refresh()));
    CHECK(manager.findMod(baseId)->folderState == LocalModFolderState::kMissing);
    CHECK(manager.review(profile).state == RegisteredResolutionState::kBlocked);
    std::filesystem::create_directories(fixture.mods / "other");
    std::ofstream(fixture.mods / "other" / "reluva.mod.ini") << "[mod]\nschema=1\nid=other\nname=Other\n";
    const Error refused = manager.relocateMod(baseId, fixture.mods / "other");
    CHECK(refused && refused.message.find("different mod (other)") != std::string::npos);
    CHECK(manager.findMod(baseId)->folderState == LocalModFolderState::kMissing);
    CHECK(ok(manager.relocateMod(baseId, moved)));
    const auto *mod = manager.findMod(baseId);
    CHECK(mod && mod->folderState == LocalModFolderState::kAvailable && mod->observed.name == "Base");
    CHECK(manager.findProfile(profile)->choices.enabledMods.front() == baseId);
    CHECK(manager.review(profile).state == RegisteredResolutionState::kReviewRequired);
}

void testProfileTransfer(const std::filesystem::path &tmp) {
    Fixture fixture(tmp);
    const auto pack = fixture.mods / "pack";
    std::filesystem::create_directories(pack);
    std::ofstream(pack / "reluva.mod.ini") << "[mod]\nschema=1\nid=pack\nname=Pack\nversion=3\n";
    ContentManager manager;
    CHECK(!fixture.open(manager));
    std::string alpha;
    std::string packId;
    std::string campaign;
    CHECK(ok(manager.addModFolder(fixture.mods / "alpha", alpha)));
    CHECK(ok(manager.addModFolder(pack, packId)));
    CHECK(ok(manager.addModFolder(fixture.mods / "campaign", campaign)));
    std::string profile;
    CHECK(ok(manager.createProfile("Shared", profile)));
    if (!manager.findProfile(profile))
        return;
    CHECK(ok(manager.setEnabled(profile, packId, true)));
    CHECK(ok(manager.setEnabled(profile, alpha, true)));
    CHECK(ok(manager.setEnabled(profile, campaign, true)));
    CHECK(ok(manager.setNative(profile, campaign)));
    CHECK(ok(manager.chooseResource(profile, "asset", alpha)));
    CHECK(ok(manager.chooseResource(profile, "sound/x.wav", "")));

    const auto out = tmp / "out";
    std::filesystem::create_directories(out);
    const auto file = out / "shared.ini";
    std::ofstream(file) << "replaced";
    CHECK(ok(manager.exportProfile(profile, file)));
    CHECK(manager.exportProfile("0123456789abcdef0123456789abcdef", out / "none.ini"));
    // Only the file asked for, and no local paths in it.
    size_t files = 0;
    for ([[maybe_unused]] const auto &entry : std::filesystem::directory_iterator(out))
        ++files;
    CHECK(files == 1);
    std::ifstream in(file);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(text.find("pack") != std::string::npos);
    CHECK(text.find(fixture.mods.string()) == std::string::npos && text.find(alpha) == std::string::npos);

    ContentProfileImport import;
    CHECK(ok(manager.readProfileImport(file, import)));
    CHECK(import.portable.name == "Shared" && import.matches.size() == 3);
    if (import.matches.size() == 3) {
        CHECK(import.matches[0].state == PortableMatchState::kUnique);
        CHECK((import.matches[0].candidates == std::vector<std::string>{packId}));
        CHECK(import.matches[1].state == PortableMatchState::kManifestless);
    }
    std::string copy;
    CHECK(manager.importProfile(import, {packId, alpha}, copy));
    CHECK(manager.importProfile(import, {alpha, packId, campaign}, copy));
    CHECK(ok(manager.importProfile(import, {packId, alpha, campaign}, copy)));
    const auto *imported = manager.findProfile(copy);
    CHECK(imported && copy != profile);
    if (imported) {
        CHECK(imported->choices.enabledMods == manager.findProfile(profile)->choices.enabledMods);
        CHECK(imported->choices.nativeMod == campaign);
        // Choices name the copy chosen for their slot, or the release.
        CHECK((imported->choices.resourceChoices ==
               std::map<std::string, std::string>{{"asset", alpha}, {"sound/x.wav", ""}}));
        // Beside the profile it was shared from, by a name of its own.
        CHECK(imported->name == "Shared (2)");
    }
    std::string third;
    CHECK(ok(manager.importProfile(import, {packId, alpha, campaign}, third)));
    CHECK(manager.findProfile(third) && manager.findProfile(third)->name == "Shared (3)");

    // A profile for another game is refused before anything is matched.
    ContentProfileImport foreign;
    ContentManager second;
    CHECK(ok(second.open(fixture.roots, fixture.main, "Elite Force", "stvef2", fixture.game)));
    const Error refused = second.readProfileImport(file, foreign);
    CHECK(refused && refused.message.find("another game") != std::string::npos);
}

// Draft files of every target, current and previous generations.
size_t draftFiles(const std::filesystem::path &data) {
    size_t count = 0;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(data)) {
        const auto name = entry.path().filename().string();
        if (name.starts_with("draft-") && (name.ends_with(".ini") || name.ends_with(".ini.previous")))
            ++count;
    }
    return count;
}

void testImportDrafts(const std::filesystem::path &tmp) {
    Fixture fixture(tmp);
    const auto pack = fixture.mods / "pack";
    const auto away = tmp / "away";
    std::filesystem::create_directories(pack);
    std::ofstream(pack / "reluva.mod.ini") << "[mod]\nschema=1\nid=pack\nname=Pack\nversion=3\n";
    ContentManager manager;
    CHECK(ok(fixture.open(manager)));
    std::string alpha;
    std::string packId;
    std::string campaign;
    CHECK(ok(manager.addModFolder(fixture.mods / "alpha", alpha)));
    CHECK(ok(manager.addModFolder(pack, packId)));
    CHECK(ok(manager.addModFolder(fixture.mods / "campaign", campaign)));
    std::string profile;
    CHECK(ok(manager.createProfile("Shared", profile)));
    if (!manager.findProfile(profile))
        return;
    // The native mod comes after the slot that will be missing.
    CHECK(ok(manager.setEnabled(profile, packId, true)));
    CHECK(ok(manager.setEnabled(profile, campaign, true)));
    CHECK(ok(manager.setEnabled(profile, alpha, true)));
    CHECK(ok(manager.setNative(profile, campaign)));
    CHECK(ok(manager.chooseResource(profile, "from-pack", packId)));
    CHECK(ok(manager.chooseResource(profile, "from-alpha", alpha)));
    CHECK(ok(manager.chooseResource(profile, "from-release", "")));
    const auto file = tmp / "shared.ini";
    CHECK(ok(manager.exportProfile(profile, file)));
    CHECK(manager.missingMods(profile).empty());

    // The pack's folder goes away: the profile and an import both lack it.
    std::filesystem::rename(pack, away);
    CHECK(ok(manager.refresh()));
    CHECK((manager.missingMods(profile) == std::vector<std::string>{packId}));
    ContentProfileImport import;
    CHECK(ok(manager.readProfileImport(file, import)));
    CHECK(import.matches.size() == 3);
    if (import.matches.size() != 3)
        return;
    CHECK(import.matches[0].state == PortableMatchState::kMissing);
    const std::vector<std::string> partial{"", campaign, alpha};
    std::string copy;
    CHECK(manager.importProfile(import, partial, copy));

    // Saved for later, reopened, then finished once the folder is found.
    CHECK(ok(manager.saveImportDraft(import, partial)));
    CHECK(!import.draftId.empty() && manager.drafts().size() == 1);
    CHECK(ok(manager.saveImportDraft(import, partial)));
    CHECK(manager.drafts().size() == 1);
    ContentProfileImport reopened;
    std::vector<std::string> selected;
    CHECK(ok(manager.openImportDraft(import.draftId, reopened, selected)));
    CHECK(selected == partial && reopened.draftId == import.draftId);
    CHECK(ok(manager.relocateMod(packId, away)));
    CHECK(manager.missingMods(profile).empty());
    CHECK(ok(manager.rematchImport(reopened)));
    CHECK(reopened.matches[0].state == PortableMatchState::kUnique);
    selected[0] = reopened.matches[0].candidates.front();
    CHECK(ok(manager.importProfile(reopened, selected, copy)));
    CHECK(manager.drafts().empty() && draftFiles(fixture.data) == 0);
    const auto *imported = manager.findProfile(copy);
    CHECK(imported && imported->choices == manager.findProfile(profile)->choices);

    // Imported without the missing mod, once the player has confirmed it.
    std::filesystem::rename(away, pack);
    CHECK(ok(manager.refresh()));
    ContentProfileImport second;
    CHECK(ok(manager.readProfileImport(file, second)));
    CHECK(ok(manager.saveImportDraft(second, partial)));
    CHECK(ok(manager.importProfile(second, partial, copy, true)));
    imported = manager.findProfile(copy);
    CHECK(imported);
    if (imported) {
        CHECK((imported->choices.enabledMods == std::vector<std::string>{campaign, alpha}));
        CHECK(imported->choices.nativeMod == campaign);
        // The left-out mod's choice goes with it; the others follow their slots.
        CHECK((imported->choices.resourceChoices ==
               std::map<std::string, std::string>{{"from-alpha", alpha}, {"from-release", ""}}));
    }
    CHECK(manager.drafts().empty());

    // A mod only a draft names is in use until the draft is discarded,
    // which deletes it; an open draft can't be deleted directly.
    std::filesystem::create_directories(fixture.mods / "unused");
    std::string unused;
    CHECK(ok(manager.addModFolder(fixture.mods / "unused", unused)));
    ContentProfileImport third;
    CHECK(ok(manager.readProfileImport(file, third)));
    CHECK(ok(manager.saveImportDraft(third, {"", "", unused})));
    CHECK(manager.drafts().size() == 1 && draftFiles(fixture.data) > 0);
    CHECK(manager.removeMod(unused));
    CHECK(deleteContentImportDraft(fixture.data / "rms" / "profiles", manager.drafts().front()));
    CHECK(ok(manager.discardImportDraft(third.draftId)));
    CHECK(manager.drafts().empty() && draftFiles(fixture.data) == 0);
    CHECK(ok(manager.removeMod(unused)));

    // A discarded draft left on disk is deleted when the manager opens.
    ContentProfileImport fourth;
    CHECK(ok(manager.readProfileImport(file, fourth)));
    CHECK(ok(manager.saveImportDraft(fourth, {"", "", ""})));
    const auto root = fixture.data / "rms" / "profiles";
    ContentImportDraft saved = manager.drafts().front();
    ContentImportDraft abandoned;
    CHECK(ok(abandonEmptyContentImportDraft(root, saved, abandoned).error));
    CHECK(ok(manager.refresh()));
    CHECK(manager.drafts().empty() && draftFiles(fixture.data) > 0);
    CHECK(ok(fixture.open(manager)));
    CHECK(draftFiles(fixture.data) == 0);
}

// A game folder reached through a symbolic link: refused, as another
// folder could take its place, by a message that names it and where it leads.
void testGameThroughLink(const std::filesystem::path &tmp) {
    Fixture fixture(tmp);
    const std::filesystem::path linked = tmp / "linked";
    std::error_code ec;
    std::filesystem::create_directory_symlink(fixture.game, linked, ec);
    if (ec) {
        // Windows lets only some accounts make one.
        std::printf("  no symbolic link made (%s): not checked\n", ec.message().c_str());
        return;
    }
    Config config;
    CHECK(!config.load(fixture.main));
    config.set("Elite Force", "path", linked.string());
    CHECK(!config.save());
    ContentManager manager;
    CHECK(ok(manager.open(fixture.roots, fixture.main, "Elite Force", "stvef", linked)));
    // The first thing kept for the game, its first profile, is refused.
    std::string profile;
    const Error refused = manager.createProfile("Main", profile);
    std::printf("  refused: %s\n", refused.message.c_str());
    CHECK(refused && profile.empty());
    const std::u8string from = linked.u8string();
    const std::u8string to = fixture.game.u8string();
    CHECK(refused.message.find(std::string(from.begin(), from.end()) + " is a symbolic link to " +
                               std::string(to.begin(), to.end())) != std::string::npos);
    // By the folder it leads to, the game is played under profiles.
    Config again;
    CHECK(!again.load(fixture.main));
    again.set("Elite Force", "path", fixture.game.string());
    CHECK(!again.save());
    ContentManager real;
    CHECK(ok(fixture.open(real)) && ok(real.createProfile("Main", profile)));
}

void testLaunchSession(const std::filesystem::path &tmp) {
    Fixture fixture(tmp);
    ContentManager manager;
    CHECK(!fixture.open(manager));
    const ContentSupport both{true, true};
    const auto game = [&](ContentSupport support) { return baseContentGame("idtech3", "stvef", "install", support); };

    // Nothing selected, or vanilla chosen: the game starts as it is.
    std::optional<ContentSessionReview> review;
    CHECK(ok(manager.prepareLaunch(game(both), review)) && !review);
    std::string alpha;
    std::string campaign;
    CHECK(ok(manager.addModFolder(fixture.mods / "alpha", alpha)));
    CHECK(ok(manager.addModFolder(fixture.mods / "campaign", campaign)));
    std::string profile;
    CHECK(ok(manager.createProfile("Main", profile)));
    if (!manager.findProfile(profile))
        return;
    CHECK(ok(manager.setEnabled(profile, alpha, true)));
    CHECK(ok(manager.setEnabled(profile, campaign, true)));
    CHECK(ok(manager.select("")));
    CHECK(ok(manager.prepareLaunch(game(both), review)) && !review);

    // Native mods enabled but none chosen: only the overlay is mounted.
    CHECK(ok(manager.select(profile)));
    CHECK(manager.prepareLaunch(game({}), review) && !review);
    const ContentSupport overlays{true, false};
    CHECK(ok(manager.prepareLaunch(game(overlays), review)) && review);
    if (!review)
        return;
    CHECK(review->candidates.reviews.size() == 1 && !review->hasWarnings() && review->warnings().empty());
    CHECK(review->effective.scope.profileId == profile && !review->effective.scope.sessionToken.empty());
    std::shared_ptr<const ContentSession> session;
    CHECK(ok(manager.startLaunch(game(overlays), *review, false, session)) && session);
    if (!session)
        return;
    CHECK(session->plan().mountedMods().size() == 1 && session->plan().mountedMods()[0].id == alpha);
    CHECK(session->plan().nativeMod().empty() && !session->plan().allowsNative(campaign));
    CHECK(std::filesystem::equivalent(session->folder(alpha), fixture.mods / "alpha") &&
          session->folder("other").empty());
    ContentSession switched;
    CHECK(session->selectNative(campaign, switched));

    // Each launch is a new session, and the game must still be the one reviewed.
    std::optional<ContentSessionReview> second;
    CHECK(ok(manager.prepareLaunch(game(both), second)) && second);
    if (!second)
        return;
    CHECK(second->effective.scope.sessionToken != review->effective.scope.sessionToken);
    CHECK(second->candidates.reviews.size() == 2);
    std::shared_ptr<const ContentSession> refused;
    CHECK(manager.startLaunch(baseContentGame("idtech3", "stvef", "reinstalled", both), *second, false, refused));
    CHECK(!refused);

    // A chosen native mod, and switching back to the base game in session.
    CHECK(ok(manager.setNative(profile, campaign)));
    CHECK(manager.prepareLaunch(game(overlays), review));
    CHECK(ok(manager.prepareLaunch(game(both), review)) && review);
    if (!review)
        return;
    CHECK(ok(manager.startLaunch(game(both), *review, false, session)) && session);
    CHECK(session->plan().nativeMod() == campaign && session->plan().mountedMods().size() == 2);
    CHECK(ok(session->selectNative("", switched)));
    CHECK(switched.plan().nativeMod().empty() && switched.plan().mountedMods().size() == 1);
    CHECK(session->plan().nativeMod() == campaign);
    CHECK(manager.profiles().size() == 1 && manager.findProfile(profile)->choices.nativeMod == campaign);

    // Editing the profile after its review refuses the start.
    CHECK(ok(manager.setNative(profile, "")));
    CHECK(manager.startLaunch(game(both), *review, false, refused));

    // Warnings need consent, for that start only.
    std::filesystem::create_directories(fixture.mods / "gold");
    std::ofstream(fixture.mods / "gold" / "reluva.mod.ini")
        << "[mod]\nschema=1\nname=Gold\n[compatibility]\ngame_versions=gold\n";
    std::string gold;
    CHECK(ok(manager.addModFolder(fixture.mods / "gold", gold)));
    CHECK(ok(manager.setEnabled(profile, gold, true)));
    CHECK(ok(manager.prepareLaunch(game(both), review)) && review);
    if (!review)
        return;
    CHECK(review->hasWarnings());
    const auto warnings = review->warnings();
    CHECK(warnings.size() == 1 && warnings[0].find("Gold") != std::string::npos);
    ReviewFailure failure;
    CHECK(manager.startLaunch(game(both), *review, false, refused, &failure));
    CHECK(failure.code == ReviewFailureCode::kWarningsNotAccepted && !refused);
    CHECK(ok(manager.startLaunch(game(both), *review, true, session)));
    CHECK(session->plan().mountedMods().size() == 2);

    // A mod's folder gone since the review refuses the start.
    CHECK(ok(manager.prepareLaunch(game(both), review)) && review);
    std::filesystem::rename(fixture.mods / "alpha", fixture.mods / "moved");
    if (review)
        CHECK(manager.startLaunch(game(both), *review, true, refused));
}

// A profile's language: a translation pack, chosen apart from its mods and
// handed to the session of a game whose engine can show it.
void testTranslation(const std::filesystem::path &tmp) {
    Fixture fixture(tmp);
    const auto pack = [&](const std::string &folder, const std::string &game) {
        std::filesystem::create_directories(fixture.mods / folder);
        std::ofstream(fixture.mods / folder / "reluva.mod.ini")
            << "[mod]\nschema=1\nname=" << folder
            << "\ntype=translation\n[compatibility]\nengine=idtech3\ngame=" << game << "\n[translation]\nlanguage=fr\n";
        std::ofstream(fixture.mods / folder / "fr.tsv") << "file\tkey\tcolumn\tenglish\ttranslation\n";
    };
    pack("French", "stvef");
    pack("Other", "stvoy");
    ContentManager manager;
    CHECK(!fixture.open(manager));
    std::string alpha;
    std::string french;
    std::string other;
    CHECK(ok(manager.addModFolder(fixture.mods / "alpha", alpha)));
    CHECK(ok(manager.addModFolder(fixture.mods / "French", french)));
    manager.addModFolder(fixture.mods / "Other", other);
    std::string profile;
    CHECK(ok(manager.createProfile("Main", profile)));
    if (!manager.findProfile(profile))
        return;
    CHECK(ok(manager.setEnabled(profile, alpha, true)));
    // Not a mod to enable; nothing but a translation for this game is a language.
    CHECK(manager.setEnabled(profile, french, true));
    CHECK(manager.setTranslation(profile, alpha));
    CHECK(other.empty() || manager.setTranslation(profile, other));
    CHECK(manager.findProfile(profile)->choices.translation.empty());
    CHECK(ok(manager.setTranslation(profile, french)));
    CHECK(manager.findProfile(profile)->choices.translation == french);
    CHECK((manager.findProfile(profile)->choices.enabledMods == std::vector<std::string>{alpha}));
    // Kept in the profile's file.
    ContentManager reopened;
    CHECK(!fixture.open(reopened));
    CHECK(reopened.findProfile(profile) && reopened.findProfile(profile)->choices.translation == french);

    // Started only where the engine can show it; then the session has it.
    CHECK(ok(manager.select(profile)));
    const auto game = [](bool translations) {
        return baseContentGame("idtech3", "stvef", "install", {true, false, translations});
    };
    std::optional<ContentSessionReview> review;
    CHECK(manager.prepareLaunch(game(false), review) && !review);
    CHECK(ok(manager.prepareLaunch(game(true), review)) && review);
    std::shared_ptr<const ContentSession> session;
    if (review)
        CHECK(ok(manager.startLaunch(game(true), *review, false, session)) && session);
    if (session) {
        const auto *translation = session->translation();
        CHECK(translation && translation->info.translationLanguage == "fr" &&
              std::filesystem::equivalent(translation->folder, fixture.mods / "French"));
        CHECK(session->plan().mountedMods().size() == 1 && session->plan().mountedMods()[0].id == alpha);
    }
    // Its folder gone since the review: refused.
    CHECK(ok(manager.prepareLaunch(game(true), review)) && review);
    std::filesystem::rename(fixture.mods / "French", fixture.mods / "Moved");
    std::shared_ptr<const ContentSession> refused;
    if (review)
        CHECK(manager.startLaunch(game(true), *review, false, refused) && !refused);
    std::filesystem::rename(fixture.mods / "Moved", fixture.mods / "French");
    CHECK(ok(manager.refresh()));

    // Not removed while a profile plays in it.
    CHECK(manager.removeMod(french));
    CHECK(ok(manager.setTranslation(profile, "")));
    CHECK(manager.findProfile(profile)->choices.translation.empty());
    // The profile's previous copy, kept to restore, names it until the next change.
    CHECK(manager.removeMod(french));
    CHECK(ok(manager.setEnabled(profile, alpha, false)));
    CHECK(ok(manager.removeMod(french)));
    CHECK(!manager.findMod(french));

    CHECK(ok(manager.addModFolder(fixture.mods / "French", french)));
    CHECK(ok(manager.setEnabled(profile, alpha, true)));
    CHECK(ok(manager.setTranslation(profile, french)));
    // Shared with its language, which comes back as the language, and goes
    // when it's left out.
    CHECK(ok(manager.exportProfile(profile, tmp / "shared.reluva-profile")));
    ContentProfileImport import;
    CHECK(ok(manager.readProfileImport(tmp / "shared.reluva-profile", import)));
    CHECK(import.portable.translationIndex == 1u && import.matches.size() == 2);
    std::string copy;
    CHECK(ok(manager.importProfile(import, {alpha, french}, copy)));
    if (const auto *imported = manager.findProfile(copy)) {
        CHECK(imported->choices.translation == french);
        CHECK((imported->choices.enabledMods == std::vector<std::string>{alpha}));
    }
    std::string without;
    CHECK(ok(manager.importProfile(import, {alpha, ""}, without, true)));
    if (const auto *imported = manager.findProfile(without))
        CHECK(imported->choices.translation.empty() && imported->choices.enabledMods.size() == 1);
    std::string onlyLanguage;
    CHECK(ok(manager.importProfile(import, {"", french}, onlyLanguage, true)));
    if (const auto *imported = manager.findProfile(onlyLanguage))
        CHECK(imported->choices.translation == french && imported->choices.enabledMods.empty());
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_manager",
                                        {
                                            {"launcher profile editing", testProfiles},
                                            {"launcher configuration sync", testLauncherConfig},
                                            {"launcher review and relocation", testReviewAndRelocate},
                                            {"launcher profile transfer", testProfileTransfer},
                                            {"launcher import drafts", testImportDrafts},
                                            {"launcher launch session", testLaunchSession},
                                            {"game through a link", testGameThroughLink},
                                            {"translation", testTranslation},
                                        });
