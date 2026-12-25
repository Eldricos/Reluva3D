// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_addon.h"
#include "common/content_capture.h"
#include "common/content_dedup.h"
#include "common/content_launch.h"
#include "common/content_official.h"
#include "common/content_package.h"
#include "common/content_profile.h"
#include "common/content_provenance.h"
#include "common/content_session.h"
#include "common/content_storage.h"
#include "common/content_transfer.h"
#include "common/mod_catalog.h"

#include <map>
#include <memory>
#include <optional>

namespace reluva {

/** A portable profile read for import, with each slot's installed candidates. */
struct ContentProfileImport {
    PortableContentProfile portable;
    std::vector<PortableMatchProposal> matches; // one per portable.mods slot
    std::string draftId;                        // the saved draft it continues, if any
};

/**
 * One game target's mods and profiles, as the launcher edits them.
 *
 * Every change reloads reluva.ini strictly, applies one checked operation
 * and saves it recoverably. The launcher keeps its own Config and saves it
 * the ordinary way, so after each change it must take this manager's
 * content keys with syncTo, or its next save would drop them. Only
 * startLaunch resolves choices, for one launch at a time.
 */
class ContentManager {
public:
    /**
     * Bind to `target` (a section of `mainIni`) without writing anything.
     * @param gamePath The game's own folder, protected from profile writes.
     */
    Error open(const ContentStorageRoots &roots, const std::filesystem::path &mainIni, const std::string &target,
               const std::string &gameId, const std::filesystem::path &gamePath);
    /** Observe the registry, this game's mods, the profiles and the selection again. */
    Error refresh();

    const std::string &target() const { return _target; }
    /** Registered copies for this game, usable or not, sorted by local ID. */
    const std::vector<RegisteredModObservation> &mods() const { return _mods; }
    /** Profiles and their lifecycle; retired and blocked ones included. */
    const std::vector<ContentProfileInventoryEntry> &profiles() const { return _profiles; }
    /** Imports saved to finish later; finished and discarded ones are left out. */
    const std::vector<ContentImportDraft> &drafts() const { return _drafts; }
    /** The profile's enabled mods whose folder can't be used now. */
    std::vector<std::string> missingMods(std::string_view profileId) const;
    /** What the next launch would use. */
    const ContentSelection &selection() const { return _selection; }
    /**
     * The last start with a mod profile, if it didn't end well: the game
     * crashed, hung or returned an error (content_launch.h). None for a
     * damaged record, which only advised.
     */
    const std::optional<ContentLaunchRecord> &lastLaunch() const { return _lastLaunch; }
    /** Forget lastLaunch(), as the player has seen it. */
    Error forgetLastLaunch();
    /** The registered copy `localId`, or null. */
    const RegisteredModObservation *findMod(std::string_view localId) const;
    /** The saved profile `profileId` if it can be edited and selected, or null. */
    const StoredContentProfile *findProfile(std::string_view profileId) const;

    /**
     * Point a mod whose folder is missing at the folder it was moved to.
     * Refused if that folder holds a different package, so the profiles
     * that name the mod keep meaning the same mod.
     */
    Error relocateMod(std::string_view localId, const std::filesystem::path &folder);
    /** Register an existing folder for this game; reuses an existing record. */
    Error addModFolder(const std::filesystem::path &folder, std::string &localId);
    /**
     * Unpack a mod's package into packageStore() (importContentPackage)
     * and register its folder for this game, as addModFolder does. A
     * package unpacked before is registered from its first folder. No
     * profile enables it: that is the player's choice. The package is
     * added to the mod's provenance, and refused if it changed while it
     * was unpacked.
     *
     * A signature beside the package (`<package>.minisig`, else
     * `<package>.sig`) is checked, with any minisign public key beside it
     * (`<package>.pub`, `minisign.pub`); one that doesn't match refuses
     * the package. The mod's first checked signer is pinned, by its
     * package ID or else its name, and a later package that isn't signed
     * by it is imported with its source marked and a warning.
     * @param warnings What the player has to be told: a signer changed.
     * @param placement Where its files go, as importContentPackage takes
     *     it; null to unpack them as they are.
     */
    Error importPackage(const std::filesystem::path &package, std::string &localId, std::vector<std::string> &warnings,
                        const ContentPackageLimits &limits = {},
                        const std::map<std::string, std::string> *placement = nullptr);
    /**
     * Accept that `localId`'s latest package isn't signed by the key its
     * earlier ones were: its signer is pinned in that key's place, if it
     * was checked, and its sources are no longer marked.
     */
    Error acceptSigner(std::string_view localId);
    /**
     * Where `localId` came from: each package it was imported from (its
     * SHA-256, name, when, and the browser's download mark) and the
     * player's note. Empty for a mod added from its folder, until noted.
     */
    Error provenance(std::string_view localId, ContentProvenance &out) const;
    /** Replace the player's note on where `localId` came from; empty removes it. */
    Error setProvenanceNote(std::string_view localId, std::string_view note);
    /**
     * Let identical files in Reluva's own stores, every game's (packages,
     * add-ons, official layers), share their disk blocks
     * (dedupContentStores). Mods registered from a player's own folders
     * are never touched.
     */
    Error shareIdenticalFiles(ContentDedupReport &report) const;
    /** Those stores, for sharing their files away from the manager (on a thread of its own). */
    std::vector<std::filesystem::path> managedStores() const;
    /** Where packages are unpacked, shared by every game. */
    const std::filesystem::path &packageStore() const { return _packageRoot; }
    /**
     * Forget a registered copy, leaving its folder untouched. Refused while
     * any profile or unfinished import, of any game, still names it.
     */
    Error removeMod(std::string_view localId);
    /** Create an inactive empty profile. */
    Error createProfile(std::string_view name, std::string &profileId);
    Error renameProfile(std::string_view profileId, std::string_view name);
    /** Copy a profile's saved choices into a new inactive profile. */
    Error duplicateProfile(std::string_view profileId, std::string_view name, std::string &copyId);
    /** Retire an inactive profile; its file and saves are kept. */
    Error retireProfile(std::string_view profileId);
    /**
     * Write the profile's choices as a portable profile at `destination`,
     * replacing what is there. It names packages, never local paths: for
     * each mod imported from one, its latest package's SHA-256, file name
     * and checked signer.
     * @param links Also the page the player's browser said each package
     *     came from (shareableContentLink), which is the player's to share.
     */
    Error exportProfile(std::string_view profileId, const std::filesystem::path &destination, bool links = false) const;
    /** Read a portable profile for this game and propose copies for each slot. */
    Error readProfileImport(const std::filesystem::path &source, ContentProfileImport &out) const;
    /** Propose copies for each slot again, after mods were added. */
    Error rematchImport(ContentProfileImport &import) const;
    /**
     * Create an inactive profile from `import`, with `selected` the copy the
     * player confirmed for each slot. With `leaveOutEmpty`, slots left empty
     * are dropped from the profile instead of refusing it. A name the game's
     * profiles already have gets a number, "Main (2)". A draft the import
     * continued is then deleted.
     */
    Error importProfile(const ContentProfileImport &import, const std::vector<std::string> &selected,
                        std::string &profileId, bool leaveOutEmpty = false);
    /**
     * Save `import` with the slots chosen so far as a draft to finish later.
     * Empty entries in `selected` stay unresolved.
     */
    Error saveImportDraft(ContentProfileImport &import, const std::vector<std::string> &selected);
    /** Reopen a saved draft; slots whose copy can't be used now come back empty. */
    Error openImportDraft(std::string_view draftId, ContentProfileImport &out,
                          std::vector<std::string> &selected) const;
    /** Discard a saved draft and delete it, so its mods are no longer in use. */
    Error discardImportDraft(std::string_view draftId);
    /** Select the profile for later launches; empty selects vanilla explicitly. */
    Error select(std::string_view profileId);

    /** Enable a mod at the top of the order (highest priority) or disable it. */
    Error setEnabled(std::string_view profileId, std::string_view localId, bool enabled);
    /** Move an enabled mod by `delta` places; positive raises its priority. */
    Error move(std::string_view profileId, std::string_view localId, int delta);
    /** Choose the profile's native mod among its enabled mods; empty for none. */
    Error setNative(std::string_view profileId, std::string_view localId);
    /**
     * Choose the language the profile plays in: a translation pack
     * registered for this game, or empty for the game's own.
     */
    Error setTranslation(std::string_view profileId, std::string_view localId);
    /** Choose whether Reluva's subtitles are shown (ContentProfile::subtitles). */
    Error setSubtitles(std::string_view profileId, std::string_view choice);
    /**
     * Choose the official layers the profile plays, in order: an
     * OfficialReleaseChoice's, or none for the game as installed.
     */
    Error setOfficial(std::string_view profileId, const std::vector<std::string> &layers);
    /**
     * The official layers the game plays without a mod profile, in order
     * (an OfficialReleaseChoice's); none for its folder as it is.
     */
    const std::vector<std::string> &targetOfficial() const { return _targetOfficial; }
    Error setTargetOfficial(const std::vector<std::string> &layers);
    /**
     * The layers a start without a mod profile plays `game` with: the
     * target's choice, checked as a profile's is (each stored layer the
     * release needs, in order). None for none; fails if they can't be had.
     */
    Error vanillaLaunch(const ContentGame &game, std::vector<OfficialContent> &out) const;
    /**
     * What a start would play `game` with, from the choices saved, without
     * a session: the selected profile's official layers and native mod
     * (none for its base game), or without a profile vanillaLaunch's
     * layers. For listing the saves that start would use: the layers are
     * checked as a launch checks them, the mods not reviewed.
     */
    Error playedContent(const ContentGame &game, std::vector<OfficialContent> &official,
                        std::optional<ContentNativeMod> &native) const;
    /**
     * Keep the official layers the game's own folder holds as layers in
     * its store (splitOfficialLayers), so its releases can be chosen; it
     * then plays `played` (in order), as before, without a profile and
     * with each profile that chose no official content.
     */
    Error keepOfficialLayers(std::vector<OfficialLayerSplit> splits, const std::vector<std::string> &played);
    /**
     * Keep an add-on (a patch, an expansion) as official layers in the
     * game's store, its folder left as it is, then play the release the
     * last of them makes: without a profile, and with each profile that
     * played what the game did. Each layer is stored as
     * storeOfficialLayer stores it, so one stored before with the same
     * files is kept; one the last needs under it that is stored already,
     * with other files (the patch from its own installer, where the
     * expansion's CD brings only its paks), is kept as it is.
     * @param game The game as its engine describes it (MetaEngine::contentGame).
     * @return A failure, with the layers kept, if the release they make
     *     can't be reached from the game's own.
     */
    Error storeAddOnLayers(const ContentGame &game, const std::vector<OfficialLayerPlan> &layers);
    /** Where this game's official layers are kept; empty until it has a target ID. */
    std::filesystem::path officialStore() const;
    /** Where the add-ons this game's folder holds are copied as mods; empty until it has a target ID. */
    std::filesystem::path addOnStore() const;
    /** The add-ons of `found` that no mod registered for this game is a copy of. */
    std::vector<ContentAddOn> untakenAddOns(const std::vector<ContentAddOn> &found) const;
    /**
     * Make each of `addOns` a mod for this game, copied into addOnStore()
     * (takeContentAddOn) and registered, and enable it in each of its
     * profiles below the mods they have, so they play what the game
     * played. `addOns` are in the order the game reads them, the one it
     * reads under the others first. A copy made before is used again, and
     * a profile that already enables one keeps it where it is.
     */
    Error takeAddOns(const std::vector<ContentAddOn> &addOns);
    /** Where the mods captured from installs patched outside Reluva are kept; empty until it has a target ID. */
    std::filesystem::path captureStore() const;
    /**
     * Compare `install`, a copy of this game patched outside Reluva, with
     * its originals: the game's own folder, then each official layer
     * stored for it (surveyContentCapture). Refused for the game's own
     * folder, a folder in it or holding it, and Reluva's own stores.
     * @param rules What its engine says of the game's files: the official
     *     ones, and the player's own.
     */
    Error surveyInstall(const std::filesystem::path &install, const ContentCaptureRules &rules,
                        ContentCaptureSurvey &out) const;
    /**
     * Keep `survey`'s changes as a mod named `name`, copied into
     * captureStore() (takeContentCapture) and registered for this game,
     * with the install it was captured from in its provenance. No profile
     * enables it: that is the player's choice.
     */
    Error captureInstall(const ContentCaptureSurvey &survey, std::string_view name, std::string &localId);
    /**
     * `game` as its engine describes it, with the official layers stored
     * for it (addOfficialLayers): the game launches resolve against.
     */
    Error officialGame(const ContentGame &game, ContentGame &out, std::vector<OfficialLayerProblem> &problems) const;

    /**
     * Manifest advice for the profile's enabled mods mounted together:
     * missing requirements, hard and soft conflicts, version mismatches and
     * a dependency order. Native mods run one at a time, so they are left
     * out. Nothing is accepted or saved.
     */
    RegisteredModResolution review(std::string_view profileId) const;
    /**
     * Reorder the mods `review` covers to `order` (lowest priority first),
     * leaving native mods where they are.
     */
    Error applyOrder(std::string_view profileId, const std::vector<std::string> &order);

    /**
     * Have the profile take `name` from `localId`, one of its enabled mods,
     * whatever their order; empty for the game's own release (its install
     * and official layers). Replaces any choice for the name. Applied at a
     * launch only while the chosen one has the file.
     */
    Error chooseResource(std::string_view profileId, std::string_view name, std::string_view localId);
    /** Drop the profile's choice for `name`, so the mods' order decides it again. */
    Error unchooseResource(std::string_view profileId, std::string_view name);

    /**
     * Files that more than one of the profile's enabled mods supplies, each
     * with its suppliers in increasing priority (layer IDs `mod:<local ID>`).
     * Mods whose folder is not available are left out; it reads no file's bytes.
     */
    Error conflicts(std::string_view profileId, std::vector<ContentConflict> &out) const;

    /**
     * Review the selected profile for one launch of `game` (as its engine
     * describes it; officialGame adds the stored layers), in a new
     * session. Leaves `out` empty when the game is to start as it is.
     * Refused when the selected profile can't be used.
     */
    Error prepareLaunch(const ContentGame &game, std::optional<ContentSessionReview> &out,
                        ReviewFailure *failure = nullptr);
    /**
     * Resolve a reviewed launch of `game`, if the game, the selection and
     * the mods it uses are as they were reviewed.
     * @param acceptWarnings The player's consent to review.warnings().
     */
    Error startLaunch(const ContentGame &game, const ContentSessionReview &review, bool acceptWarnings,
                      std::shared_ptr<const ContentSession> &out, ReviewFailure *failure = nullptr);

    /**
     * Replace `config`'s content keys for this target with the saved ones,
     * and let its next save replace the file this manager wrote
     * (Config::adoptFile).
     */
    void syncTo(Config &config) const;

private:
    std::vector<PortableModCandidate> portableCatalog() const;
    Error loadMain(Config &out) const;
    Error officialLayers(const ContentGame &game, const std::vector<std::string> &chosen, const char *whose,
                         std::vector<OfficialContent> &out) const;
    Error prepareTarget(Config &main);
    Error editProfile(std::string_view profileId, const std::function<Error(ContentProfile &)> &edit);

    ContentStorageRoots _roots;
    std::filesystem::path _mainIni;
    std::filesystem::path _registryPath;
    std::filesystem::path _profileRoot;
    std::filesystem::path _officialRoot;
    std::filesystem::path _addOnRoot;
    std::filesystem::path _captureRoot;
    std::filesystem::path _packageRoot;
    std::filesystem::path _provenanceRoot;
    std::filesystem::path _signersPath;
    std::filesystem::path _gamePath;
    std::string _target;
    std::string _gameId;
    std::string _engine;
    std::string _targetId;
    std::vector<std::string> _targetOfficial;
    LocalModRegistry _registry;
    std::vector<RegisteredModObservation> _mods;
    std::vector<ContentProfileInventoryEntry> _profiles;
    std::vector<ContentImportDraft> _drafts;
    std::vector<ContentImportDraft> _finishedDrafts;
    ContentSelection _selection;
    std::optional<ContentLaunchRecord> _lastLaunch;
    std::map<std::string, std::string> _contentKeys;
};

/**
 * The ids of the official layers stored for `target`, a section of
 * `config` (listOfficialLayers): none before the content system has given
 * it a target ID. Reads only the store, for a list of many games.
 */
Error storedOfficialLayers(const ContentStorageRoots &roots, const Config &config, const std::string &target,
                           std::vector<std::string> &out);

} // namespace reluva
