// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_manager.h"
#include "common/subtitles.h"

#include "common/content_mount.h"
#include "common/content_names.h"
#include "common/content_path_checks.h"
#include "common/content_read.h"
#include "common/mod_directory_archive.h"

#include <algorithm>
#include <chrono>
#include <optional>

namespace reluva {

namespace {

bool isContentKey(const std::string &key) {
    return key.starts_with("content.");
}

// The target's own release choice (setTargetOfficial). Not "official",
// which embedded profiles' keys end in.
constexpr const char *kTargetOfficialKey = "content.release_layers";

std::vector<std::string> splitIds(const std::string &text) {
    std::vector<std::string> ids;
    size_t start = 0;
    while (start < text.size()) {
        const auto end = std::min(text.find(',', start), text.size());
        ids.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    return ids;
}

bool isNativeMod(const RegisteredModObservation *mod) {
    return mod && mod->metadataUsable && mod->observed.kind == ContentKind::kNativeMod;
}

} // namespace

Error ContentManager::open(const ContentStorageRoots &roots, const std::filesystem::path &mainIni,
                           const std::string &target, const std::string &gameId,
                           const std::filesystem::path &gamePath) {
    ContentManagementPaths paths;
    if (Error e = contentManagementPaths(roots, paths))
        return e;
    if (target.empty() || !validContentId(gameId) || mainIni.empty() || gamePath.empty())
        return Error::fail("Invalid content target");
    _roots = roots;
    _mainIni = mainIni;
    _registryPath = paths.registry;
    _profileRoot = paths.profiles;
    _officialRoot = paths.official;
    _addOnRoot = paths.addOns;
    _captureRoot = paths.captures;
    _packageRoot = paths.packages;
    _provenanceRoot = paths.provenance;
    _signersPath = paths.signers;
    _gamePath = gamePath;
    _target = target;
    _gameId = gameId;
    _targetId.clear();
    if (Error e = refresh())
        return e;
    // Left by an interrupted discard or an earlier version that kept them.
    if (_finishedDrafts.empty())
        return Error::success();
    for (const auto &draft : _finishedDrafts)
        (void)deleteContentImportDraft(_profileRoot, draft);
    return refresh();
}

Error ContentManager::loadMain(Config &out) const {
    if (Error e = out.loadStrict(_mainIni, true))
        return e;
    if (!out.hasSection(_target))
        return Error::fail("Game target is not configured: " + _target);
    return Error::success();
}

Error ContentManager::refresh() {
    Config main;
    if (Error e = loadMain(main))
        return e;
    // Until a mod is added there is no management folder, and no registry.
    LocalModRegistry registry;
    if (std::filesystem::exists(_registryPath.parent_path()))
        if (Error e = registry.load(_registryPath))
            return e;
    std::vector<RegisteredModObservation> all;
    std::vector<RegisteredModObservation> mods;
    if (Error e = inspectRegisteredMods(registry, all))
        return e;
    if (Error e = registeredModsForGame(all, _gameId, mods))
        return e;
    const auto targetId = main.get(_target, "content.target_id");
    ContentTargetInventory inventory;
    // A target that never had a profile has no folder to inspect yet.
    if (!targetId.empty() && std::filesystem::exists(_profileRoot))
        if (Error e = inspectContentTargetInventory(main, _target, _profileRoot, inventory))
            return e;
    std::vector<ContentImportDraft> drafts;
    std::vector<ContentImportDraft> finished;
    for (auto &entry : inventory.drafts) {
        if (!entry.primaryUsable)
            continue;
        if (entry.state == ContentDraftLifecycle::kCompleted || entry.state == ContentDraftLifecycle::kAbandoned)
            finished.push_back(std::move(entry.draft));
        else if (entry.draft.disposition == ContentDraftDisposition::kOpen &&
                 (entry.state == ContentDraftLifecycle::kUnresolved || entry.state == ContentDraftLifecycle::kReady))
            drafts.push_back(std::move(entry.draft));
    }
    _registry = std::move(registry);
    _mods = std::move(mods);
    _profiles = std::move(inventory.profiles);
    _drafts = std::move(drafts);
    _finishedDrafts = std::move(finished);
    _selection = inspectContentSelection(main, _target, _profileRoot);
    _targetId = targetId;
    _lastLaunch.reset();
    if (!_targetId.empty())
        (void)readContentLaunch(_roots, _targetId, _lastLaunch);
    _targetOfficial = splitIds(main.get(_target, kTargetOfficialKey));
    _engine = main.get(_target, "engine");
    _contentKeys.clear();
    for (const auto &[key, value] : main.values(_target))
        if (isContentKey(key))
            _contentKeys.emplace(key, value);
    return Error::success();
}

const RegisteredModObservation *ContentManager::findMod(std::string_view localId) const {
    const auto it = std::find_if(_mods.begin(), _mods.end(), [&](const auto &row) { return row.record.id == localId; });
    return it == _mods.end() ? nullptr : &*it;
}

const StoredContentProfile *ContentManager::findProfile(std::string_view profileId) const {
    for (const auto &entry : _profiles)
        if (entry.primaryUsable && entry.profile.profileId == profileId &&
            (entry.state == ContentProfileLifecycle::kInactive || entry.state == ContentProfileLifecycle::kSelected))
            return &entry.profile;
    return nullptr;
}

Error ContentManager::prepareTarget(Config &main) {
    std::string targetId;
    const bool assigned = !main.get(_target, "content.target_id").empty();
    if (Error e = ensureContentTargetIdentity(main, _target, targetId))
        return e;
    if (!assigned)
        if (Error e = main.saveRecoverable())
            return e;
    std::error_code ec;
    std::filesystem::create_directories(_profileRoot, ec);
    if (ec)
        return Error::fail("Cannot create the profile folder: " + ec.message());
    std::filesystem::path directory;
    if (Error e = prepareRegisteredProfileDirectory(_profileRoot, targetId, _registry, {_gamePath}, directory))
        return e;
    _targetId = targetId;
    return Error::success();
}

namespace {

// A file beside a package, if it's there and small enough to be a signature or a key.
std::optional<std::string> besideFile(const std::filesystem::path &file) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(contentLongPath(file), ec))
        return std::nullopt;
    std::vector<uint8_t> bytes;
    if (readContentFile(file, 64 * 1024, bytes))
        return std::nullopt;
    return std::string(bytes.begin(), bytes.end());
}

// What names a mod across its versions, which each unpack to a folder of their own; empty if nothing does.
std::string pinName(const RegisteredModObservation *mod) {
    std::string name;
    if (mod && !mod->packageId.empty())
        name = "id:" + mod->packageId;
    else if (mod && mod->metadataUsable && !mod->observed.name.empty())
        name = "name:" + mod->observed.name;
    return validContentProvenanceText(name, false) ? name : "";
}

std::string signerText(const ContentSigner &signer) {
    return signer.format + " key " + signer.id;
}

} // namespace

Error ContentManager::importPackage(const std::filesystem::path &package, std::string &localId,
                                    std::vector<std::string> &warnings, const ContentPackageLimits &limits,
                                    const std::map<std::string, std::string> *placement) {
    if (_packageRoot.empty())
        return Error::fail("No game is open for mods");
    ContentPackageSource source;
    if (Error e = hashContentFile(package, source.bytes, source.sha256))
        return e;
    const auto name = package.filename().u8string();
    source.fileName.assign(name.begin(), name.end());
    if (!validContentProvenanceText(source.fileName, false))
        source.fileName = "(a name that isn't text)";
    source.importedAt =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    source.mark = readContentDownloadMark(package);
    auto signatureFile = std::filesystem::path(package) += ".minisig";
    auto signature = besideFile(signatureFile);
    if (!signature) {
        signatureFile = std::filesystem::path(package) += ".sig";
        signature = besideFile(signatureFile);
    }
    if (signature) {
        std::vector<std::string> keys;
        for (const auto &key : {std::filesystem::path(package) += ".pub", package.parent_path() / "minisign.pub"})
            if (auto text = besideFile(key))
                keys.push_back(std::move(*text));
        ContentSignatureCheck check;
        if (Error e = checkContentSignature(package, *signature, keys, check)) {
            const auto name = signatureFile.filename().u8string();
            return Error::fail(e.message + ". To import it unsigned, move " + std::string(name.begin(), name.end()) +
                               " away.");
        }
        source.signature = std::move(check);
    }
    std::filesystem::path folder;
    if (Error e = importContentPackage(_packageRoot, package, limits, folder, placement))
        return e;
    // The record has to name the package that was unpacked, not one put in its place meanwhile.
    ContentPackageSource after;
    if (Error e = hashContentFile(package, after.bytes, after.sha256))
        return e;
    if (after.sha256 != source.sha256)
        return Error::fail(source.fileName + " changed while it was unpacked");
    std::string id;
    if (Error e = addModFolder(folder, id))
        return e;
    localId = id;
    if (const std::string pinned = pinName(findMod(id)); !pinned.empty()) {
        ContentSignerPins pins;
        if (Error e = loadContentSignerPins(_signersPath, pins))
            return Error::fail("Added, but its signer can't be checked: " + e.message);
        const auto pin = pins.find(pinned);
        const bool checked = source.signature && source.signature->unchecked.empty();
        if (pin == pins.end() && checked) {
            pins.emplace(pinned, source.signature->signer);
            if (Error e = saveContentSignerPins(_signersPath, pins))
                return Error::fail("Added, but its signer can't be kept: " + e.message);
        } else if (pin != pins.end() && !(checked && source.signature->signer == pin->second)) {
            source.signerChanged = true;
            const std::string now = !source.signature ? "this package isn't signed"
                                    : checked         ? "this one is signed by " + signerText(source.signature->signer)
                                                      : "this one's signature can't be checked";
            warnings.push_back(source.fileName + ": earlier packages of this mod were signed by " +
                               signerText(pin->second) + ", but " + now +
                               ". Make sure it comes from the mod's author before you use it.");
        }
    }
    const auto file = contentProvenancePath(_provenanceRoot, id);
    ContentProvenance provenance;
    if (Error e = loadContentProvenance(file, provenance))
        return Error::fail("Added, but where it came from can't be kept: " + e.message);
    if (addContentPackageSource(provenance, std::move(source)))
        if (Error e = saveContentProvenance(file, provenance))
            return Error::fail("Added, but where it came from can't be kept: " + e.message);
    return Error::success();
}

Error ContentManager::acceptSigner(std::string_view localId) {
    const auto *mod = findMod(localId);
    if (!mod)
        return Error::fail("Mod is not registered for this game");
    const auto file = contentProvenancePath(_provenanceRoot, localId);
    ContentProvenance provenance;
    if (Error e = loadContentProvenance(file, provenance))
        return e;
    const auto latest = std::find_if(provenance.packages.rbegin(), provenance.packages.rend(),
                                     [](const ContentPackageSource &source) { return source.signerChanged; });
    if (latest == provenance.packages.rend())
        return Error::fail("No package of this mod has a new signer");
    const std::string pinned = pinName(mod);
    if (latest->signature && latest->signature->unchecked.empty() && !pinned.empty()) {
        ContentSignerPins pins;
        if (Error e = loadContentSignerPins(_signersPath, pins))
            return e;
        pins[pinned] = latest->signature->signer;
        if (Error e = saveContentSignerPins(_signersPath, pins))
            return e;
    }
    for (auto &source : provenance.packages)
        source.signerChanged = false;
    return saveContentProvenance(file, provenance);
}

Error ContentManager::provenance(std::string_view localId, ContentProvenance &out) const {
    if (!findMod(localId))
        return Error::fail("Mod is not registered for this game");
    return loadContentProvenance(contentProvenancePath(_provenanceRoot, localId), out);
}

Error ContentManager::setProvenanceNote(std::string_view localId, std::string_view note) {
    if (!findMod(localId))
        return Error::fail("Mod is not registered for this game");
    if (!validContentProvenanceText(note, true))
        return Error::fail("A note is text of at most " + std::to_string(kMaxContentProvenanceText) +
                           " bytes, without control characters");
    const auto file = contentProvenancePath(_provenanceRoot, localId);
    ContentProvenance provenance;
    if (Error e = loadContentProvenance(file, provenance))
        return e;
    provenance.note = note;
    return saveContentProvenance(file, provenance);
}

Error ContentManager::shareIdenticalFiles(ContentDedupReport &report) const {
    if (_packageRoot.empty())
        return Error::fail("No game is open for mods");
    return dedupContentStores(managedStores(), report);
}

std::vector<std::filesystem::path> ContentManager::managedStores() const {
    if (_packageRoot.empty())
        return {};
    return {_packageRoot, _addOnRoot, _captureRoot, _officialRoot};
}

Error ContentManager::addModFolder(const std::filesystem::path &folder, std::string &localId) {
    std::error_code ec;
    const auto absolute = std::filesystem::absolute(folder, ec);
    if (ec)
        return Error::fail("Invalid mod folder");
    std::filesystem::create_directories(_registryPath.parent_path(), ec);
    if (ec)
        return Error::fail("Cannot create the registry folder: " + ec.message());
    LocalModRegistry registry;
    if (Error e = registry.load(_registryPath))
        return e;
    std::string id;
    if (Error e = registry.registerFolder(_gameId, absolute, "", id))
        return e;
    if (Error e = registry.save())
        return e;
    // Take the manifest's package ID and metadata now, so the list shows
    // the mod's own name rather than its folder's.
    std::vector<RegisteredModObservation> rows;
    if (Error e = inspectRegisteredMods(registry, rows))
        return e;
    const auto row = std::find_if(rows.begin(), rows.end(), [&](const auto &item) { return item.record.id == id; });
    if (row != rows.end() && row->metadataUsable) {
        if (Error e = refreshRegisteredModMetadata(registry, *row, true))
            return e;
        if (Error e = registry.save())
            return e;
    }
    localId = std::move(id);
    return refresh();
}

Error ContentManager::relocateMod(std::string_view localId, const std::filesystem::path &folder) {
    std::error_code ec;
    const auto absolute = std::filesystem::absolute(folder, ec);
    if (ec)
        return Error::fail("Invalid mod folder");
    LocalModRegistry registry;
    if (Error e = registry.load(_registryPath))
        return e;
    if (Error e = registry.relocate(localId, absolute))
        return e;
    // Checked before anything is saved: the record keeps its package until
    // the new folder's manifest is read.
    std::vector<RegisteredModObservation> rows;
    if (Error e = inspectRegisteredMods(registry, rows))
        return e;
    const auto row =
        std::find_if(rows.begin(), rows.end(), [&](const auto &item) { return item.record.id == localId; });
    if (row == rows.end())
        return Error::fail("Unknown local mod identity");
    if (row->packageMismatch)
        return Error::fail("That folder holds a different mod (" + row->packageId + ")");
    if (row->metadataUsable)
        if (Error e = refreshRegisteredModMetadata(registry, *row, false))
            return e;
    if (Error e = registry.save())
        return e;
    return refresh();
}

Error ContentManager::removeMod(std::string_view localId) {
    const auto *mod = findMod(localId);
    if (!mod)
        return Error::fail("Mod is not registered for this game");
    // The reference scan needs the profile folder even before any profile.
    std::error_code ec;
    std::filesystem::create_directories(_profileRoot, ec);
    if (ec)
        return Error::fail("Cannot create the profile folder: " + ec.message());
    const std::string id = mod->record.id;
    if (Error e = removeUnreferencedLocalMod(_registryPath, _mainIni, _profileRoot, mod->record).error)
        return e;
    // The ID is never given again, so a record left behind would only be clutter.
    std::filesystem::remove(contentLongPath(contentProvenancePath(_provenanceRoot, id)), ec);
    return refresh();
}

Error ContentManager::createProfile(std::string_view name, std::string &profileId) {
    Config main;
    if (Error e = loadMain(main))
        return e;
    if (Error e = prepareTarget(main))
        return e;
    StoredContentProfile created;
    if (Error e = createTargetContentProfile(main, _target, _profileRoot, name, {}, created))
        return e;
    profileId = created.profileId;
    return refresh();
}

Error ContentManager::renameProfile(std::string_view profileId, std::string_view name) {
    const auto *profile = findProfile(profileId);
    if (!profile)
        return Error::fail("Profile not found");
    Config main;
    if (Error e = loadMain(main))
        return e;
    StoredContentProfile renamed;
    if (Error e = renameTargetContentProfile(main, _target, _profileRoot, *profile, name, renamed).error)
        return e;
    return refresh();
}

Error ContentManager::duplicateProfile(std::string_view profileId, std::string_view name, std::string &copyId) {
    const auto *profile = findProfile(profileId);
    if (!profile)
        return Error::fail("Profile not found");
    Config main;
    if (Error e = loadMain(main))
        return e;
    StoredContentProfile copy;
    if (Error e = duplicateTargetContentProfile(main, _target, _profileRoot, *profile, name, copy))
        return e;
    copyId = copy.profileId;
    return refresh();
}

Error ContentManager::retireProfile(std::string_view profileId) {
    const auto *profile = findProfile(profileId);
    if (!profile)
        return Error::fail("Profile not found");
    Config main;
    if (Error e = loadMain(main))
        return e;
    if (Error e = retireTargetContentProfile(main, _target, _profileRoot, *profile).error)
        return e;
    return refresh();
}

Error ContentManager::select(std::string_view profileId) {
    std::string revision;
    if (!profileId.empty()) {
        const auto *profile = findProfile(profileId);
        if (!profile)
            return Error::fail("Profile not found");
        revision = profile->revision;
    }
    Config main;
    if (Error e = loadMain(main))
        return e;
    if (Error e = activateStoredContentProfile(main, _target, _profileRoot, profileId, revision))
        return e;
    return refresh();
}

Error ContentManager::editProfile(std::string_view profileId, const std::function<Error(ContentProfile &)> &edit) {
    const auto *found = findProfile(profileId);
    if (!found)
        return Error::fail("Profile not found");
    auto profile = *found;
    if (Error e = edit(profile.choices))
        return e;
    if (Error e = writeStoredContentProfile(_profileRoot, profile))
        return e;
    return refresh();
}

Error ContentManager::setEnabled(std::string_view profileId, std::string_view localId, bool enabled) {
    const auto *mod = findMod(localId);
    if (enabled && !mod)
        return Error::fail("Mod is not registered for this game");
    if (enabled && mod->metadataUsable && mod->observed.kind == ContentKind::kTranslation)
        return Error::fail("A translation is chosen as the profile's language, not enabled as a mod");
    return editProfile(profileId, [&](ContentProfile &choices) {
        auto &mods = choices.enabledMods;
        const auto it = std::find(mods.begin(), mods.end(), localId);
        if (enabled == (it != mods.end()))
            return Error::success();
        if (enabled) {
            mods.emplace_back(localId);
        } else {
            mods.erase(it);
            if (choices.nativeMod == localId)
                choices.nativeMod.clear();
            // A disabled mod supplies nothing, so its choices go with it.
            std::erase_if(choices.resourceChoices, [&](const auto &choice) { return choice.second == localId; });
        }
        return Error::success();
    });
}

Error ContentManager::forgetLastLaunch() {
    if (_targetId.empty())
        return Error::success();
    if (Error e = clearContentLaunch(_roots, _targetId))
        return e;
    _lastLaunch.reset();
    return Error::success();
}

Error ContentManager::chooseResource(std::string_view profileId, std::string_view name, std::string_view localId) {
    const std::string key = normalizeArchiveName(name);
    return editProfile(profileId, [&](ContentProfile &choices) {
        if (!localId.empty() &&
            std::find(choices.enabledMods.begin(), choices.enabledMods.end(), localId) == choices.enabledMods.end())
            return Error::fail("Mod is not enabled in this profile");
        if (!validResourceChoiceName(key))
            return Error::fail("Not a file a profile can choose: " + std::string(name));
        choices.resourceChoices[key] = localId;
        return Error::success();
    });
}

Error ContentManager::unchooseResource(std::string_view profileId, std::string_view name) {
    const std::string key = normalizeArchiveName(name);
    return editProfile(profileId, [&](ContentProfile &choices) {
        choices.resourceChoices.erase(key);
        return Error::success();
    });
}

Error ContentManager::move(std::string_view profileId, std::string_view localId, int delta) {
    return editProfile(profileId, [&](ContentProfile &choices) {
        auto &mods = choices.enabledMods;
        const auto it = std::find(mods.begin(), mods.end(), localId);
        if (it == mods.end())
            return Error::fail("Mod is not enabled in this profile");
        const auto from = static_cast<std::ptrdiff_t>(it - mods.begin());
        const auto last = static_cast<std::ptrdiff_t>(mods.size()) - 1;
        const auto to = std::clamp<std::ptrdiff_t>(from + delta, 0, last);
        if (to > from)
            std::rotate(mods.begin() + from, mods.begin() + from + 1, mods.begin() + to + 1);
        else if (to < from)
            std::rotate(mods.begin() + to, mods.begin() + from, mods.begin() + from + 1);
        return Error::success();
    });
}

Error ContentManager::setNative(std::string_view profileId, std::string_view localId) {
    if (!localId.empty()) {
        const auto *mod = findMod(localId);
        if (!mod || !mod->metadataUsable || mod->observed.kind != ContentKind::kNativeMod)
            return Error::fail("Only a native mod can be the native selection");
    }
    return editProfile(profileId, [&](ContentProfile &choices) {
        if (!localId.empty() &&
            std::find(choices.enabledMods.begin(), choices.enabledMods.end(), localId) == choices.enabledMods.end())
            return Error::fail("Enable the native mod before selecting it");
        choices.nativeMod = localId;
        return Error::success();
    });
}

Error ContentManager::setTranslation(std::string_view profileId, std::string_view localId) {
    if (!localId.empty()) {
        const auto *mod = findMod(localId);
        if (!mod || !mod->metadataUsable || mod->observed.kind != ContentKind::kTranslation)
            return Error::fail("Only a translation can be the profile's language");
        if (mod->observed.engine != _engine || mod->observed.game != _gameId)
            return Error::fail("The translation is for another game");
    }
    return editProfile(profileId, [&](ContentProfile &choices) {
        choices.translation = localId;
        return Error::success();
    });
}

Error ContentManager::setSubtitles(std::string_view profileId, std::string_view choice) {
    if (!validSubtitleChoice(choice))
        return Error::fail("Not a subtitles setting: " + std::string(choice));
    return editProfile(profileId, [&](ContentProfile &choices) {
        choices.subtitles = choice;
        return Error::success();
    });
}

RegisteredModResolution ContentManager::review(std::string_view profileId) const {
    const auto *profile = findProfile(profileId);
    if (!profile) {
        RegisteredModResolution missing;
        missing.diagnostic = "Profile not found";
        return missing;
    }
    std::vector<std::string> group;
    for (const auto &id : profile->choices.enabledMods)
        if (!isNativeMod(findMod(id)))
            group.push_back(id);
    if (group.empty()) {
        RegisteredModResolution empty;
        empty.state = RegisteredResolutionState::kReady;
        return empty;
    }
    return resolveRegisteredModGroup(_mods, group, _engine, _gameId);
}

Error ContentManager::applyOrder(std::string_view profileId, const std::vector<std::string> &order) {
    return editProfile(profileId, [&](ContentProfile &choices) {
        std::vector<std::string> group;
        for (const auto &id : choices.enabledMods)
            if (!isNativeMod(findMod(id)))
                group.push_back(id);
        if (!std::is_permutation(group.begin(), group.end(), order.begin(), order.end()))
            return Error::fail("The order doesn't hold the profile's enabled mods");
        auto next = order.begin();
        for (auto &id : choices.enabledMods)
            if (!isNativeMod(findMod(id)))
                id = *next++;
        return Error::success();
    });
}

std::vector<PortableModCandidate> ContentManager::portableCatalog() const {
    std::vector<PortableModCandidate> catalog;
    // Registered for this game, so a manifest that names no engine or game
    // vouches for this one.
    for (const auto &mod : _mods) {
        if (!mod.metadataUsable || mod.folderState != LocalModFolderState::kAvailable || mod.packageMismatch ||
            (!mod.observed.engine.empty() && mod.observed.engine != _engine) ||
            (!mod.observed.game.empty() && mod.observed.game != _gameId))
            continue;
        PortableModCandidate candidate{mod.record.id,     mod.packageId, mod.observed.version,
                                       mod.observed.name, _engine,       _gameId};
        candidate.translation = mod.observed.kind == ContentKind::kTranslation;
        // A copy whose record can't be read is offered all the same, as one whose packages aren't known.
        ContentProvenance provenance;
        if (!loadContentProvenance(contentProvenancePath(_provenanceRoot, mod.record.id), provenance) &&
            !provenance.packages.empty()) {
            for (const auto &source : provenance.packages)
                candidate.packages.push_back(source.sha256);
            const auto &latest = provenance.packages.back();
            candidate.source.sha256 = latest.sha256;
            candidate.source.fileName = latest.fileName;
            if (latest.signature && latest.signature->unchecked.empty())
                candidate.source.signer = latest.signature->signer;
            // The page it was linked from says more than a download address, which may not last.
            if (latest.mark)
                candidate.source.link = shareableContentLink(latest.mark->referrer).empty()
                                            ? shareableContentLink(latest.mark->url)
                                            : shareableContentLink(latest.mark->referrer);
        }
        catalog.push_back(std::move(candidate));
    }
    return catalog;
}

Error ContentManager::exportProfile(std::string_view profileId, const std::filesystem::path &destination,
                                    bool links) const {
    const auto *profile = findProfile(profileId);
    if (!profile)
        return Error::fail("Profile not found");
    PortableContentProfile portable;
    if (Error e = exportContentProfileWithRegistry(*profile, _engine, _gameId, portableCatalog(), _registry, portable))
        return e;
    if (!links)
        for (auto &mod : portable.mods)
            mod.source.link.clear();
    // The managed writer leaves lock and backup files beside its output,
    // so it writes inside RMS storage and only the finished file is copied.
    std::error_code ec;
    const auto staging = _registryPath.parent_path() / "export";
    std::filesystem::remove_all(staging, ec);
    std::filesystem::create_directories(staging, ec);
    if (ec)
        return Error::fail("Cannot prepare the export: " + ec.message());
    const auto staged = staging / "profile.ini";
    Error result = writePortableContentProfile(staged, portable);
    if (!result) {
        std::filesystem::copy_file(staged, destination, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec)
            result = Error::fail("Cannot write " + destination.filename().string() + ": " + ec.message());
    }
    std::filesystem::remove_all(staging, ec);
    return result;
}

Error ContentManager::readProfileImport(const std::filesystem::path &source, ContentProfileImport &out) const {
    ContentProfileImport next;
    if (Error e = readPortableContentProfile(source, next.portable))
        return e;
    if (next.portable.engine != _engine || next.portable.game != _gameId)
        return Error::fail("That profile is for another game (" + next.portable.game + ")");
    if (Error e = proposePortableMatches(next.portable, portableCatalog(), next.matches))
        return e;
    out = std::move(next);
    return Error::success();
}

Error ContentManager::rematchImport(ContentProfileImport &import) const {
    return proposePortableMatches(import.portable, portableCatalog(), import.matches);
}

Error ContentManager::importProfile(const ContentProfileImport &import, const std::vector<std::string> &selected,
                                    std::string &profileId, bool leaveOutEmpty) {
    if (selected.size() != import.portable.mods.size())
        return Error::fail("Choose a copy for each of the profile's mods");
    PortableContentProfile portable = import.portable;
    std::vector<std::string> chosen = selected;
    if (leaveOutEmpty) {
        portable.mods.clear();
        portable.nativeIndex.reset();
        portable.translationIndex.reset();
        portable.resourceChoices.clear();
        chosen.clear();
        std::map<size_t, size_t> kept; // slot in the import -> slot kept
        for (size_t i = 0; i < selected.size(); ++i) {
            if (selected[i].empty())
                continue;
            if (import.portable.nativeIndex == i)
                portable.nativeIndex = portable.mods.size();
            if (import.portable.translationIndex == i)
                portable.translationIndex = portable.mods.size();
            kept.emplace(i, portable.mods.size());
            portable.mods.push_back(import.portable.mods[i]);
            chosen.push_back(selected[i]);
        }
        // A mod left out supplies nothing, so its choices go with it.
        for (const auto &[name, slot] : import.portable.resourceChoices)
            if (!slot)
                portable.resourceChoices.emplace(name, slot);
            else if (const auto it = kept.find(*slot); it != kept.end())
                portable.resourceChoices.emplace(name, it->second);
    }
    Config main;
    if (Error e = loadMain(main))
        return e;
    if (Error e = prepareTarget(main))
        return e;
    StoredContentProfile imported;
    if (Error e = importContentProfile(portable, _engine, _gameId, _targetId, portableCatalog(), chosen, imported))
        return e;
    // Beside a profile of the same name, say the player's own shared and
    // taken back, it's told apart by a number.
    std::string name = imported.name;
    const auto taken = [this](const std::string &candidate) {
        return std::any_of(_profiles.begin(), _profiles.end(),
                           [&](const ContentProfileInventoryEntry &entry) { return entry.profile.name == candidate; });
    };
    for (int n = 2; taken(name); ++n)
        name = imported.name + " (" + std::to_string(n) + ")";
    StoredContentProfile created;
    if (Error e = createTargetContentProfile(main, _target, _profileRoot, name, imported.choices, created))
        return e;
    profileId = created.profileId;
    // The profile exists either way; a draft left behind only lists again.
    if (!import.draftId.empty())
        if (Error e = discardImportDraft(import.draftId))
            return e;
    return refresh();
}

Error ContentManager::saveImportDraft(ContentProfileImport &import, const std::vector<std::string> &selected) {
    if (selected.size() != import.portable.mods.size())
        return Error::fail("Draft slots don't match the profile's mods");
    Config main;
    if (Error e = loadMain(main))
        return e;
    if (Error e = prepareTarget(main))
        return e;
    ContentImportDraft draft;
    if (import.draftId.empty()) {
        draft.targetId = _targetId;
        draft.portable = import.portable;
        if (Error e = newContentIdentity(draft.draftId))
            return e;
    } else if (Error e = readContentImportDraft(_profileRoot, _targetId, import.draftId, draft)) {
        return e;
    }
    draft.selected = selected;
    if (Error e = writeContentImportDraft(_profileRoot, draft))
        return e;
    import.draftId = draft.draftId;
    return refresh();
}

Error ContentManager::openImportDraft(std::string_view draftId, ContentProfileImport &out,
                                      std::vector<std::string> &selected) const {
    ContentImportDraft draft;
    if (Error e = readContentImportDraft(_profileRoot, _targetId, draftId, draft))
        return e;
    ContentProfileImport next;
    next.portable = draft.portable;
    next.draftId = draft.draftId;
    if (Error e = rematchImport(next))
        return e;
    auto chosen = draft.selected;
    chosen.resize(next.portable.mods.size());
    // A copy removed or moved since the draft was saved has to be chosen again.
    const auto catalog = portableCatalog();
    for (auto &id : chosen)
        if (std::none_of(catalog.begin(), catalog.end(), [&](const auto &mod) { return mod.localId == id; }))
            id.clear();
    out = std::move(next);
    selected = std::move(chosen);
    return Error::success();
}

Error ContentManager::discardImportDraft(std::string_view draftId) {
    ContentImportDraft draft;
    if (Error e = readContentImportDraft(_profileRoot, _targetId, draftId, draft))
        return e;
    ContentImportDraft discarded;
    if (Error e = abandonEmptyContentImportDraft(_profileRoot, draft, discarded).error)
        return e;
    if (Error e = deleteContentImportDraft(_profileRoot, discarded))
        return e;
    return refresh();
}

std::vector<std::string> ContentManager::missingMods(std::string_view profileId) const {
    std::vector<std::string> missing;
    if (const auto *profile = findProfile(profileId))
        for (const auto &id : profile->choices.enabledMods) {
            const auto *mod = findMod(id);
            if (!mod || mod->folderState != LocalModFolderState::kAvailable || !mod->metadataUsable)
                missing.push_back(id);
        }
    return missing;
}

Error ContentManager::conflicts(std::string_view profileId, std::vector<ContentConflict> &out) const {
    const auto *profile = findProfile(profileId);
    if (!profile)
        return Error::fail("Profile not found");
    ContentStack stack;
    for (const auto &id : profile->choices.enabledMods) {
        const auto *mod = findMod(id);
        if (!mod || mod->folderState != LocalModFolderState::kAvailable)
            continue;
        auto archive = std::make_unique<ModDirectoryArchive>();
        if (Error e = archive->open(mod->record.folder))
            return Error::fail(mod->record.folder.filename().string() + ": " + e.message);
        const auto kind = mod->metadataUsable ? mod->observed.kind : ContentKind::kCommunityOverlay;
        if (Error e = stack.add({"mod:" + id, kind, std::move(archive), {}}))
            return e;
    }
    out = stack.conflicts();
    return Error::success();
}

Error ContentManager::setOfficial(std::string_view profileId, const std::vector<std::string> &layers) {
    return editProfile(profileId, [&](ContentProfile &choices) {
        choices.officialContent = layers;
        return Error::success();
    });
}

Error ContentManager::setTargetOfficial(const std::vector<std::string> &layers) {
    if (!validContentIds(layers))
        return Error::fail("Invalid official layer list");
    Config main;
    if (Error e = loadMain(main))
        return e;
    std::string text;
    for (const auto &id : layers)
        text += (text.empty() ? "" : ",") + id;
    if (text.empty())
        main.unset(_target, kTargetOfficialKey);
    else
        main.set(_target, kTargetOfficialKey, text);
    if (Error e = main.saveRecoverable())
        return e;
    return refresh();
}

Error ContentManager::vanillaLaunch(const ContentGame &game, std::vector<OfficialContent> &out) const {
    return officialLayers(game, _targetOfficial, "game", out);
}

Error ContentManager::officialLayers(const ContentGame &game, const std::vector<std::string> &chosen, const char *whose,
                                     std::vector<OfficialContent> &out) const {
    if (chosen.empty()) {
        out.clear();
        return Error::success();
    }
    const std::string owner = std::string("The ") + whose + "'s";
    if (!validContentIds(chosen))
        return Error::fail(owner + " chosen release is unreadable; choose it again");
    ContentGame stored;
    std::vector<OfficialLayerProblem> problems;
    if (Error e = officialGame(game, stored, problems))
        return e;
    ContentProfile choices;
    choices.officialContent = chosen;
    const auto release = contentChoiceRelease(stored, choices);
    if (release.empty())
        return Error::fail(owner + " official content isn't installed: " + chosen.back());
    OfficialConfigurationProposal proposal;
    if (Error e = proposeOfficialConfiguration(stored.graph, stored.evidence, release, proposal))
        return e;
    std::vector<std::string> ids;
    for (const auto &layer : proposal.configuration.layers)
        ids.push_back(layer.id);
    if (ids != chosen)
        return Error::fail(owner + " chosen release is made another way now; choose it again");
    out = std::move(proposal.configuration.layers);
    return Error::success();
}

Error ContentManager::playedContent(const ContentGame &game, std::vector<OfficialContent> &official,
                                    std::optional<ContentNativeMod> &native) const {
    if (_selection.state != ContentSelectionState::kSelected) {
        native.reset();
        return vanillaLaunch(game, official);
    }
    const ContentProfile &choices = _selection.profile.choices;
    std::vector<OfficialContent> layers;
    if (Error e = officialLayers(game, choices.officialContent, "profile", layers))
        return e;
    std::optional<ContentNativeMod> mod;
    if (!choices.nativeMod.empty()) {
        const RegisteredModObservation *found = findMod(choices.nativeMod);
        if (!found || !found->metadataUsable)
            return Error::fail("The profile's game mod isn't readable: " + choices.nativeMod);
        mod = ContentNativeMod{found->observed, found->record.folder};
    }
    official = std::move(layers);
    native = std::move(mod);
    return Error::success();
}

Error ContentManager::keepOfficialLayers(std::vector<OfficialLayerSplit> splits,
                                         const std::vector<std::string> &played) {
    if (!validContentIds(played))
        return Error::fail("Invalid official layer list");
    Config main;
    if (Error e = loadMain(main))
        return e;
    if (Error e = prepareTarget(main))
        return e;
    std::vector<OfficialLayerManifest> stored;
    if (Error e = splitOfficialLayers(officialStore(), std::move(splits), stored))
        return e;
    if (Error e = setTargetOfficial(played))
        return e;
    // The profiles played the folder as it was.
    std::vector<std::string> profiles;
    for (const auto &entry : _profiles)
        if (const auto *profile = findProfile(entry.profile.profileId);
            profile && profile->choices.officialContent.empty())
            profiles.push_back(profile->profileId);
    for (const auto &id : profiles)
        if (Error e = setOfficial(id, played))
            return e;
    return Error::success();
}

Error ContentManager::storeAddOnLayers(const ContentGame &game, const std::vector<OfficialLayerPlan> &layers) {
    if (layers.empty())
        return Error::fail("The add-on has no files to keep");
    Config main;
    if (Error e = loadMain(main))
        return e;
    if (Error e = prepareTarget(main))
        return e;
    const std::vector<std::string> before = _targetOfficial;
    std::vector<std::string> kept;
    if (Error e = listOfficialLayers(officialStore(), kept))
        return e;
    for (size_t i = 0; i < layers.size(); ++i) {
        // A layer the add-on needs under it, stored already (split from
        // the folder, or the patch's own installer), is the same release.
        if (i + 1 < layers.size() && std::find(kept.begin(), kept.end(), layers[i].id) != kept.end())
            continue;
        OfficialLayerManifest stored;
        if (Error e = storeOfficialLayer(officialStore(), layers[i], stored))
            return e;
    }
    ContentGame withLayers;
    std::vector<OfficialLayerProblem> problems;
    if (Error e = officialGame(game, withLayers, problems))
        return e;
    std::vector<OfficialReleaseChoice> choices;
    if (Error e = officialReleaseChoices(withLayers, choices))
        return e;
    const std::string &release = layers.back().resultRelease;
    const auto made = std::find_if(choices.begin(), choices.end(),
                                   [&](const OfficialReleaseChoice &choice) { return choice.release == release; });
    if (made == choices.end()) {
        for (const OfficialLayerProblem &problem : problems)
            if (problem.id == layers.back().id)
                return Error::fail("The add-on is kept, but can't be played: " + problem.reason);
        return Error::fail("The add-on is kept, but release " + release +
                           " can't be made from the game's own; choose a release in Mods...");
    }
    const std::vector<std::string> played = made->layers;
    if (Error e = setTargetOfficial(played))
        return e;
    // A profile that played what the game played goes on doing so.
    std::vector<std::string> following;
    for (const auto &entry : _profiles)
        if (const auto *profile = findProfile(entry.profile.profileId);
            profile && profile->choices.officialContent == before)
            following.push_back(profile->profileId);
    for (const auto &id : following)
        if (Error e = setOfficial(id, played))
            return e;
    return Error::success();
}

std::filesystem::path ContentManager::officialStore() const {
    if (_targetId.empty())
        return {};
    return _officialRoot / ("target-" + _targetId);
}

std::filesystem::path ContentManager::addOnStore() const {
    if (_targetId.empty())
        return {};
    return _addOnRoot / ("target-" + _targetId);
}

std::vector<ContentAddOn> ContentManager::untakenAddOns(const std::vector<ContentAddOn> &found) const {
    const auto store = addOnStore();
    std::vector<ContentAddOn> out;
    for (const auto &addOn : found) {
        const auto folder = store.empty() ? std::filesystem::path() : findContentAddOn(store, addOn);
        // The registry keeps folders canonical, which may be spelled
        // otherwise (a Windows short name).
        const bool registered =
            !folder.empty() && std::any_of(_mods.begin(), _mods.end(), [&](const RegisteredModObservation &mod) {
                std::error_code ec;
                return std::filesystem::equivalent(mod.record.folder, folder, ec) && !ec;
            });
        if (!registered)
            out.push_back(addOn);
    }
    return out;
}

Error ContentManager::takeAddOns(const std::vector<ContentAddOn> &addOns) {
    Config main;
    if (Error e = loadMain(main))
        return e;
    if (Error e = prepareTarget(main))
        return e;
    std::vector<std::string> ids;
    for (const auto &addOn : addOns) {
        std::filesystem::path folder;
        if (Error e = takeContentAddOn(addOnStore(), addOn, folder))
            return e;
        std::string id;
        if (Error e = addModFolder(folder, id))
            return e;
        ids.push_back(std::move(id));
    }
    std::vector<std::string> profiles;
    for (const auto &entry : _profiles)
        if (findProfile(entry.profile.profileId))
            profiles.push_back(entry.profile.profileId);
    for (const auto &profile : profiles)
        if (Error e = editProfile(profile, [&](ContentProfile &choices) {
                auto &mods = choices.enabledMods;
                std::vector<std::string> under;
                for (const auto &id : ids)
                    if (std::find(mods.begin(), mods.end(), id) == mods.end() &&
                        std::find(under.begin(), under.end(), id) == under.end())
                        under.push_back(id);
                mods.insert(mods.begin(), under.begin(), under.end());
                return Error::success();
            }))
            return e;
    return Error::success();
}

std::filesystem::path ContentManager::captureStore() const {
    if (_targetId.empty())
        return {};
    return _captureRoot / ("target-" + _targetId);
}

Error ContentManager::surveyInstall(const std::filesystem::path &install, const ContentCaptureRules &rules,
                                    ContentCaptureSurvey &out) const {
    if (_packageRoot.empty())
        return Error::fail("No game is open for mods");
    // A folder in, or holding, one of these would compare the originals with themselves.
    const auto within = [](const std::filesystem::path &inner, const std::filesystem::path &outer) {
        std::error_code ec;
        const auto a = std::filesystem::weakly_canonical(inner, ec);
        const auto b = std::filesystem::weakly_canonical(outer, ec);
        const auto rest = a.lexically_relative(b);
        return !rest.empty() && *rest.begin() != "..";
    };
    if (within(install, _gamePath) || within(_gamePath, install))
        return Error::fail("That's the game's own folder, or holds it or is in it: choose a copy patched outside "
                           "Reluva");
    for (const auto &store : {_packageRoot, _addOnRoot, _captureRoot, _officialRoot})
        if (within(install, store) || within(store, install))
            return Error::fail("That folder holds, or is in, Reluva's own copies");
    std::vector<std::filesystem::path> originals{_gamePath};
    if (const auto store = officialStore(); !store.empty()) {
        std::vector<std::string> layers;
        if (Error e = listOfficialLayers(store, layers))
            return e;
        for (const auto &id : layers)
            originals.push_back(officialLayerFiles(store, id));
    }
    return surveyContentCapture(install, originals, rules, out);
}

Error ContentManager::captureInstall(const ContentCaptureSurvey &survey, std::string_view name, std::string &localId) {
    Config main;
    if (Error e = loadMain(main))
        return e;
    if (Error e = prepareTarget(main))
        return e;
    std::filesystem::path folder;
    if (Error e = takeContentCapture(captureStore(), survey, name, folder))
        return e;
    std::string id;
    if (Error e = addModFolder(folder, id))
        return e;
    localId = id;
    ContentCaptureSource source;
    const auto text = survey.install.u8string();
    source.folder.assign(text.begin(), text.end());
    if (!validContentProvenanceText(source.folder, false))
        source.folder = "(a folder whose name isn't text)";
    source.capturedAt =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    source.files = survey.kept.size();
    const auto file = contentProvenancePath(_provenanceRoot, id);
    ContentProvenance provenance;
    if (Error e = loadContentProvenance(file, provenance))
        return Error::fail("Added, but where it came from can't be kept: " + e.message);
    // The first capture is where it came from; one made again of the same changes adds nothing.
    if (!provenance.capture) {
        provenance.capture = std::move(source);
        if (Error e = saveContentProvenance(file, provenance))
            return Error::fail("Added, but where it came from can't be kept: " + e.message);
    }
    return Error::success();
}

Error ContentManager::officialGame(const ContentGame &game, ContentGame &out,
                                   std::vector<OfficialLayerProblem> &problems) const {
    auto next = game;
    std::vector<OfficialLayerProblem> found;
    if (const auto store = officialStore(); !store.empty())
        if (Error e = addOfficialLayers(store, next, found))
            return e;
    out = std::move(next);
    problems = std::move(found);
    return Error::success();
}

Error ContentManager::prepareLaunch(const ContentGame &game, std::optional<ContentSessionReview> &out,
                                    ReviewFailure *failure) {
    if (Error e = refresh())
        return e;
    if (_selection.state == ContentSelectionState::kUnavailable)
        return Error::fail("The selected mod profile can't be used: " + _selection.diagnostic);
    if (_selection.state != ContentSelectionState::kSelected) {
        out.reset();
        return Error::success();
    }
    ContentGame stored;
    std::vector<OfficialLayerProblem> problems;
    if (Error e = officialGame(game, stored, problems))
        return e;
    std::string sessionToken;
    if (Error e = newContentIdentity(sessionToken))
        return e;
    ContentSessionReview review;
    if (Error e = prepareContentSession(stored, _selection.profile, sessionToken, _mods, review, failure))
        return e;
    out = std::move(review);
    return Error::success();
}

Error ContentManager::startLaunch(const ContentGame &game, const ContentSessionReview &review, bool acceptWarnings,
                                  std::shared_ptr<const ContentSession> &out, ReviewFailure *failure) {
    if (Error e = refresh())
        return e;
    // Read again: a layer changed since the review fails the start.
    ContentGame stored;
    std::vector<OfficialLayerProblem> problems;
    if (Error e = officialGame(game, stored, problems))
        return e;
    // The ini may have changed between the review and the player's answer.
    if (_selection.state != ContentSelectionState::kSelected ||
        _selection.profile.profileId != review.profile.profileId ||
        _selection.profile.revision != review.profile.revision)
        return Error::fail("The selected mod profile changed; review it again");
    auto session = std::make_shared<ContentSession>();
    if (Error e = startContentSession(stored, review, acceptWarnings, _mods, *session, failure))
        return e;
    out = std::move(session);
    return Error::success();
}

void ContentManager::syncTo(Config &config) const {
    // This manager saved the file since `config` read it; with the keys
    // taken, `config`'s next save may replace it. Unreadable, that save
    // refuses instead.
    (void)config.adoptFile();
    if (!config.hasSection(_target))
        return;
    for (const auto &[key, value] : config.values(_target))
        if (isContentKey(key) && !_contentKeys.contains(key))
            config.unset(_target, key);
    for (const auto &[key, value] : _contentKeys)
        config.set(_target, key, value);
}

Error storedOfficialLayers(const ContentStorageRoots &roots, const Config &config, const std::string &target,
                           std::vector<std::string> &out) {
    out.clear();
    const std::string targetId = config.get(target, "content.target_id");
    if (targetId.empty())
        return Error::success();
    if (!validLocalContentId(targetId))
        return Error::fail("The game's content ID is unreadable");
    ContentManagementPaths paths;
    if (Error e = contentManagementPaths(roots, paths))
        return e;
    return listOfficialLayers(paths.official / ("target-" + targetId), out);
}

} // namespace reluva
