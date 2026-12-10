// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_profile.h"
#include "common/content_storage.h"
#include "common/content_transfer.h"
#include "common/mod_catalog.h"

namespace reluva {

/** A portable profile read for import, with each slot's installed candidates. */
struct ContentProfileImport {
    PortableContentProfile portable;
    std::vector<PortableMatchProposal> matches; // one per portable.mods slot
};

/**
 * One game target's mods and profiles, as the launcher edits them.
 *
 * Every change reloads reluva.ini strictly, applies one checked operation
 * and saves it recoverably. The launcher keeps its own Config and saves it
 * the ordinary way, so after each change it must take this manager's
 * content keys with syncTo, or its next save would drop them. Nothing here
 * resolves or authorizes a launch; it only records choices.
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
    /** What the next launch would use. */
    const ContentSelection &selection() const { return _selection; }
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
     * replacing what is there. It names packages, never local paths.
     */
    Error exportProfile(std::string_view profileId, const std::filesystem::path &destination) const;
    /** Read a portable profile for this game and propose copies for each slot. */
    Error readProfileImport(const std::filesystem::path &source, ContentProfileImport &out) const;
    /**
     * Create an inactive profile from `import`, with `selected` the copy the
     * player confirmed for each slot.
     */
    Error importProfile(const ContentProfileImport &import, const std::vector<std::string> &selected,
                        std::string &profileId);
    /** Select the profile for later launches; empty selects vanilla explicitly. */
    Error select(std::string_view profileId);

    /** Enable a mod at the top of the order (highest priority) or disable it. */
    Error setEnabled(std::string_view profileId, std::string_view localId, bool enabled);
    /** Move an enabled mod by `delta` places; positive raises its priority. */
    Error move(std::string_view profileId, std::string_view localId, int delta);
    /** Choose the profile's native mod among its enabled mods; empty for none. */
    Error setNative(std::string_view profileId, std::string_view localId);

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
     * Files that more than one of the profile's enabled mods supplies, each
     * with its suppliers in increasing priority (layer IDs `mod:<local ID>`).
     * Mods whose folder is not available are left out; it reads no file's bytes.
     */
    Error conflicts(std::string_view profileId, std::vector<ContentConflict> &out) const;

    /** Replace `config`'s content keys for this target with the saved ones. */
    void syncTo(Config &config) const;

private:
    std::vector<PortableModCandidate> portableCatalog() const;
    Error loadMain(Config &out) const;
    Error prepareTarget(Config &main);
    Error editProfile(std::string_view profileId, const std::function<Error(ContentProfile &)> &edit);

    ContentStorageRoots _roots;
    std::filesystem::path _mainIni;
    std::filesystem::path _registryPath;
    std::filesystem::path _profileRoot;
    std::filesystem::path _gamePath;
    std::string _target;
    std::string _gameId;
    std::string _engine;
    std::string _targetId;
    LocalModRegistry _registry;
    std::vector<RegisteredModObservation> _mods;
    std::vector<ContentProfileInventoryEntry> _profiles;
    ContentSelection _selection;
    std::map<std::string, std::string> _contentKeys;
};

} // namespace reluva
