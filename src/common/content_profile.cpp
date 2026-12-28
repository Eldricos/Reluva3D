// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_profile.h"

#include "common/subtitles.h"
#include "common/content_transfer.h"

#include "common/archive.h"
#include "common/config.h"

#include "common/content_names.h"
#include "common/content_identity.h"
#include "common/content_path_checks.h"
#include "common/fs.h"

#include <algorithm>
#include <charconv>
#include <map>
#include <set>

namespace reluva {

namespace {

Error checkMigrationSelection(const Config &config, const std::string &target, std::string_view profileId);

Error validateIds(const std::vector<std::string> &ids) {
    if (ids.size() > 10000)
        return Error::fail("Content reference count exceeds limit");
    std::set<std::string> seen;
    for (const auto &id : ids)
        if (!validContentId(id) || !seen.insert(id).second)
            return Error::fail("Invalid or repeated content ID: " + id);
    return Error::success();
}

Error parseList(std::string_view text, std::vector<std::string> &out) {
    if (text.empty())
        return Error::success();
    while (true) {
        if (out.size() >= 10000)
            return Error::fail("Content reference count exceeds limit");
        const auto comma = text.find(',');
        out.emplace_back(text.substr(0, comma));
        if (comma == std::string_view::npos)
            break;
        text.remove_prefix(comma + 1);
    }
    return validateIds(out);
}

std::string joinList(const std::vector<std::string> &ids) {
    std::string text;
    for (const auto &id : ids) {
        if (!text.empty())
            text += ',';
        text += id;
    }
    return text;
}

Error validateProfile(const ContentProfile &profile) {
    if (Error e = validateIds(profile.enabledMods))
        return e;
    if (Error e = validateIds(profile.officialContent))
        return e;
    if (!profile.nativeMod.empty()) {
        bool found = false;
        for (const auto &id : profile.enabledMods)
            if (id == profile.nativeMod)
                found = true;
        if (!found)
            return Error::fail("Native selection is not enabled: " + profile.nativeMod);
    }
    if (!profile.translation.empty()) {
        if (Error e = validateIds({profile.translation}))
            return e;
        if (std::find(profile.enabledMods.begin(), profile.enabledMods.end(), profile.translation) !=
            profile.enabledMods.end())
            return Error::fail("A translation is chosen as a language, not enabled as a mod: " + profile.translation);
    }
    if (!validSubtitleChoice(profile.subtitles))
        return Error::fail("Not a subtitles setting: " + profile.subtitles);
    if (profile.resourceChoices.size() > kMaxResourceChoices)
        return Error::fail("Too many per-resource choices");
    for (const auto &[name, id] : profile.resourceChoices) {
        if (!validResourceChoiceName(name))
            return Error::fail("Invalid per-resource choice: " + name);
        if (!id.empty() &&
            std::find(profile.enabledMods.begin(), profile.enabledMods.end(), id) == profile.enabledMods.end())
            return Error::fail("Per-resource choice of a mod that isn't enabled: " + name);
    }
    return Error::success();
}

bool validTarget(const Config &config, const std::string &target, const std::string &profileId) {
    return !target.empty() && target != Config::kGlobalSection && !Config::isEngineSection(target) &&
           config.hasSection(target) && validContentId(profileId);
}

std::string prefix(const std::string &profileId) {
    return "content." + profileId + ".";
}

bool officialKind(ContentKind kind) {
    return kind == ContentKind::kOfficialPatch || kind == ContentKind::kOfficialExpansion ||
           kind == ContentKind::kOfficialBonus;
}

Error resolveOfficial(const ContentProfile &profile, const std::vector<OfficialContent> &catalog, std::string &release,
                      std::vector<OfficialContent> &layers) {
    std::map<std::string, const OfficialContent *> byId;
    for (const auto &item : catalog) {
        if (!validContentId(item.id) || !officialKind(item.kind) || !byId.emplace(item.id, &item).second)
            return Error::fail("Invalid or duplicate official content: " + item.id);
        if (!validContentIds(item.required) || !validContentIds(item.conflicts))
            return Error::fail("Invalid official catalog references: " + item.id);
        if (Error e = validateOfficialChanges(item))
            return e;
    }
    const std::set<std::string> selected(profile.officialContent.begin(), profile.officialContent.end());
    std::set<std::string> applied;
    for (const auto &id : profile.officialContent) {
        const auto it = byId.find(id);
        if (it == byId.end())
            return Error::fail("Missing official content: " + id);
        const auto &item = *it->second;
        for (const auto &required : item.required)
            if (!applied.count(required))
                return Error::fail(id + " requires earlier official content " + required);
        for (const auto &conflict : item.conflicts)
            if (selected.count(conflict))
                return Error::fail(id + " conflicts with " + conflict);
        if (!item.sourceRelease.empty() && item.sourceRelease != release)
            return Error::fail("Wrong source release for " + id);
        if (!item.resultRelease.empty())
            release = item.resultRelease;
        layers.push_back(item);
        applied.insert(id);
    }
    return Error::success();
}

} // namespace

bool validResourceChoiceName(std::string_view name) {
    return validContentName(name) && normalizeArchiveName(name) == name && !isContentManagementName(name);
}

Error loadContentProfile(const Config &config, const std::string &target, const std::string &profileId,
                         ContentProfile &out) {
    if (!validTarget(config, target, profileId))
        return Error::fail("Invalid content target or profile ID");
    const auto key = prefix(profileId);
    ContentProfile profile;
    const auto schema = config.get(target, key + "schema");
    if (schema != "1") {
        if (config.has(target, key + "schema") || config.has(target, key + "mods") ||
            config.has(target, key + "official") || config.has(target, key + "native"))
            return Error::fail("Missing or unsupported content profile schema");
        out = {};
        return Error::success();
    }
    if (!config.has(target, key + "mods") || !config.has(target, key + "official") ||
        !config.has(target, key + "native"))
        return Error::fail("Incomplete content profile");
    if (Error e = parseList(config.get(target, key + "mods"), profile.enabledMods))
        return e;
    if (Error e = parseList(config.get(target, key + "official"), profile.officialContent))
        return e;
    profile.nativeMod = config.get(target, key + "native");
    if (Error e = validateProfile(profile))
        return e;
    out = std::move(profile);
    return Error::success();
}

Error storeContentProfile(Config &config, const std::string &target, const std::string &profileId,
                          const ContentProfile &profile) {
    if (!validTarget(config, target, profileId))
        return Error::fail("Invalid content target or profile ID");
    if (Error e = validateProfile(profile))
        return e;
    if (!profile.resourceChoices.empty())
        return Error::fail("Per-resource choices are kept only in a profile's own file");
    if (!profile.translation.empty())
        return Error::fail("A translation is kept only in a profile's own file");
    if (!profile.subtitles.empty())
        return Error::fail("A subtitles setting is kept only in a profile's own file");
    const auto key = prefix(profileId);
    config.set(target, key + "schema", "1");
    config.set(target, key + "mods", joinList(profile.enabledMods));
    config.set(target, key + "official", joinList(profile.officialContent));
    config.set(target, key + "native", profile.nativeMod);
    return Error::success();
}

Error saveContentProfile(Config &config, const std::string &target, const std::string &profileId,
                         const ContentProfile &profile) {
    Config next = config;
    if (Error e = storeContentProfile(next, target, profileId, profile))
        return e;
    if (Error e = next.saveAtomic())
        return e;
    config = std::move(next);
    return Error::success();
}

Error contentProfilePath(const std::filesystem::path &root, std::string_view targetId, std::string_view profileId,
                         std::filesystem::path &out) {
    if (!root.is_absolute() || !validLocalContentId(targetId) || !validLocalContentId(profileId))
        return Error::fail("Invalid profile root or identity");
    for (const auto &part : root.relative_path())
        if (part == "." || part == "..")
            return Error::fail("Invalid profile root component");
    // Prefix components so reserved device names cannot become filenames.
    out = root / ("target-" + std::string(targetId)) / ("profile-" + std::string(profileId) + ".ini");
    return Error::success();
}

namespace {

// Per-resource choices sit in their own section, which names them as a
// required feature so that a Reluva without them refuses the profile rather
// than playing it without its choices.
constexpr const char *kChoicesSection = "resources";
constexpr const char *kChoicesFeature = "resource-choices";
constexpr std::string_view kReleaseChoice = "release";

Error decodeResourceChoices(const Config &file, std::map<std::string, std::string> &out) {
    if (!file.hasSection(kChoicesSection))
        return Error::success();
    auto values = file.values(kChoicesSection);
    const auto feature = values.find("required_features");
    if (feature == values.end() || feature->second != kChoicesFeature)
        return Error::fail("Unsupported per-resource choices");
    values.erase(feature);
    if (values.empty() || values.size() > kMaxResourceChoices)
        return Error::fail("Invalid per-resource choice count");
    std::map<std::string, std::string> choices;
    for (size_t i = 1; i <= values.size(); ++i) {
        const auto value = values.find(std::to_string(i));
        if (value == values.end())
            return Error::fail("Per-resource choices aren't numbered from 1");
        const auto colon = value->second.find(':');
        if (colon == std::string::npos)
            return Error::fail("Invalid per-resource choice " + value->first);
        std::string layer = value->second.substr(0, colon);
        if (layer == kReleaseChoice)
            layer.clear();
        else if (!validLocalContentId(layer))
            return Error::fail("Invalid per-resource choice " + value->first);
        if (!choices.emplace(value->second.substr(colon + 1), std::move(layer)).second)
            return Error::fail("Repeated per-resource choice " + value->first);
    }
    out = std::move(choices);
    return Error::success();
}

void encodeResourceChoices(Config &file, const std::map<std::string, std::string> &choices) {
    file.removeSection(kChoicesSection);
    if (choices.empty())
        return;
    file.set(kChoicesSection, "required_features", kChoicesFeature);
    size_t i = 0;
    for (const auto &[name, layer] : choices)
        file.set(kChoicesSection, std::to_string(++i),
                 (layer.empty() ? std::string(kReleaseChoice) : layer) + ":" + name);
}

Error decodeStoredProfile(const Config &file, std::string_view targetId, std::string_view profileId,
                          StoredContentProfile &out) {
    Config features = file;
    if (features.hasSection(kChoicesSection) && features.get(kChoicesSection, "required_features") == kChoicesFeature)
        features.unset(kChoicesSection, "required_features");
    if (Error e = features.checkRequiredFeatures())
        return e;
    if (file.get("profile", "schema") != "1" || file.get("profile", "target") != targetId ||
        file.get("profile", "id") != profileId || file.get("profile", "name").empty() || !file.has("content", "mods") ||
        !file.has("content", "official") || !file.has("content", "native"))
        return Error::fail("Missing, damaged or mismatched content profile");
    StoredContentProfile next;
    next.targetId = targetId;
    next.profileId = profileId;
    next.name = file.get("profile", "name");
    next.revision = file.get("profile", "revision");
    if (!validLocalContentId(next.revision))
        return Error::fail("Invalid profile revision");
    if (Error e = parseList(file.get("content", "mods"), next.choices.enabledMods))
        return e;
    if (Error e = parseList(file.get("content", "official"), next.choices.officialContent))
        return e;
    next.choices.nativeMod = file.get("content", "native");
    // Absent from profiles saved before translations.
    next.choices.translation = file.get("content", "translation");
    // And before subtitles.
    next.choices.subtitles = file.get("content", "subtitles");
    if (Error e = decodeResourceChoices(file, next.choices.resourceChoices))
        return e;
    if (Error e = validateProfile(next.choices))
        return e;
    for (const auto &id : next.choices.enabledMods)
        if (!validLocalContentId(id))
            return Error::fail("Stored profile requires local mod identities");
    if (!next.choices.translation.empty() && !validLocalContentId(next.choices.translation))
        return Error::fail("Stored profile requires local mod identities");
    out = std::move(next);
    return Error::success();
}

} // namespace

Error readStoredContentProfile(const std::filesystem::path &root, std::string_view targetId, std::string_view profileId,
                               StoredContentProfile &out) {
    std::filesystem::path path;
    if (Error e = contentProfilePath(root, targetId, profileId, path))
        return e;
    Config file;
    if (Error e = file.loadStrict(path, false, kProfileIniLimit, IniValueEncoding::kManaged))
        return e;
    return decodeStoredProfile(file, targetId, profileId, out);
}

Error writeStoredContentProfile(const std::filesystem::path &root, StoredContentProfile &profile) {
    return writeStoredContentProfileDetailed(root, profile).error;
}

ConfigSaveResult writeStoredContentProfileDetailed(const std::filesystem::path &root, StoredContentProfile &profile,
                                                   const ConfigSaveFault &fault) {
    const auto failed = [](Error error) { return ConfigSaveResult{ConfigSaveState::kFailed, std::move(error)}; };
    std::filesystem::path path;
    if (Error e = contentProfilePath(root, profile.targetId, profile.profileId, path))
        return failed(std::move(e));
    if (profile.name.empty())
        return failed(Error::fail("Profile display name is required"));
    if (Error e = validateProfile(profile.choices))
        return failed(std::move(e));
    for (const auto &id : profile.choices.enabledMods)
        if (!validLocalContentId(id))
            return failed(Error::fail("Stored profile requires local mod identities"));
    if (!profile.choices.translation.empty() && !validLocalContentId(profile.choices.translation))
        return failed(Error::fail("Stored profile requires local mod identities"));
    Config file;
    if (Error e = file.loadStrict(path, true, kProfileIniLimit, IniValueEncoding::kManaged)) {
        if (Error pending = Config::checkNoPendingTransaction(path))
            return {ConfigSaveState::kRecoveryRequired, std::move(pending)};
        return failed(std::move(e));
    }
    if (file.loadedFile()) {
        StoredContentProfile previous;
        if (Error e = decodeStoredProfile(file, profile.targetId, profile.profileId, previous))
            return failed(std::move(e));
        if (profile.revision.empty() || previous.revision != profile.revision)
            return failed(Error::fail("Profile changed since load; reload before saving"));
    } else if (!profile.revision.empty()) {
        return failed(Error::fail("Previously loaded profile is missing"));
    }
    file.set("profile", "schema", "1");
    file.set("profile", "target", profile.targetId);
    file.set("profile", "id", profile.profileId);
    file.set("profile", "name", profile.name);
    file.set("content", "mods", joinList(profile.choices.enabledMods));
    file.set("content", "official", joinList(profile.choices.officialContent));
    file.set("content", "native", profile.choices.nativeMod);
    if (profile.choices.translation.empty())
        file.unset("content", "translation");
    else
        file.set("content", "translation", profile.choices.translation);
    if (profile.choices.subtitles.empty())
        file.unset("content", "subtitles");
    else
        file.set("content", "subtitles", profile.choices.subtitles);
    encodeResourceChoices(file, profile.choices.resourceChoices);
    auto result = file.saveRecoverableDetailed(
        fault,
        [&](const Config &generation) {
            StoredContentProfile ignored;
            return decodeStoredProfile(generation, profile.targetId, profile.profileId, ignored);
        },
        "profile");
    if (result.state == ConfigSaveState::kCommitted)
        profile.revision = file.generation();
    return result;
}

ConfigReconcileResult reconcileStoredProfile(const std::filesystem::path &root, std::string_view targetId,
                                             std::string_view profileId) {
    std::filesystem::path path;
    if (Error e = contentProfilePath(root, targetId, profileId, path))
        return {ConfigReconcileState::kBlocked, std::move(e)};
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, targetId, lifecycle))
        return {ConfigReconcileState::kBlocked, std::move(e)};
    return Config::reconcileSaveTransactionDetailed(path, kProfileIniLimit, IniValueEncoding::kManaged,
                                                    [&](const Config &file) {
                                                        StoredContentProfile ignored;
                                                        return decodeStoredProfile(file, targetId, profileId, ignored);
                                                    });
}

Error inspectStoredProfileQuarantine(const std::filesystem::path &root, std::string_view targetId,
                                     std::string_view profileId, ConfigRecoveryFile which, ConfigQuarantine &out) {
    std::filesystem::path path;
    if (Error e = contentProfilePath(root, targetId, profileId, path))
        return e;
    return Config::inspectDomainQuarantine(
        path, which, out, kProfileIniLimit, IniValueEncoding::kManaged,
        [target = std::string(targetId), id = std::string(profileId)](const Config &file) {
            StoredContentProfile ignored;
            return decodeStoredProfile(file, target, id, ignored);
        });
}

Error readStoredContentProfileBackup(const std::filesystem::path &root, std::string_view targetId,
                                     std::string_view profileId, StoredContentProfile &out) {
    std::filesystem::path path;
    if (Error e = contentProfilePath(root, targetId, profileId, path))
        return e;
    Config file;
    if (Error e = file.loadBackup(path, kProfileIniLimit, IniValueEncoding::kManaged))
        return e;
    return decodeStoredProfile(file, targetId, profileId, out);
}

Error inspectContentProfileRecovery(const std::filesystem::path &root, std::string_view targetId,
                                    std::string_view profileId, ContentProfileRecovery &out) {
    ContentProfileRecovery next;
    if (Error e = contentProfilePath(root, targetId, profileId, next._path))
        return e;
    if (Error e = next._snapshot.loadBackup(next._path, kProfileIniLimit, IniValueEncoding::kManaged))
        return e;
    if (Error e = decodeStoredProfile(next._snapshot, targetId, profileId, next._profile))
        return e;
    out = std::move(next);
    return Error::success();
}

Error confirmContentProfileRecovery(ContentProfileRecovery &inspection, StoredContentProfile &out) {
    std::filesystem::path preserved;
    return confirmContentProfileRecovery(inspection, out, false, preserved);
}

Error confirmContentProfileRecovery(ContentProfileRecovery &inspection, StoredContentProfile &out, bool preservePrimary,
                                    std::filesystem::path &preservedPath) {
    auto result = confirmContentProfileRecoveryDetailed(inspection, out, preservePrimary);
    preservedPath = std::move(result.preservedPath);
    return result.error;
}

ConfigRecoveryResult confirmContentProfileRecoveryDetailed(ContentProfileRecovery &inspection,
                                                           StoredContentProfile &out, bool preservePrimary,
                                                           const ConfigSaveFault &fault) {
    if (inspection._path.empty())
        return {ConfigSaveState::kFailed, Error::fail("Profile recovery requires a current inspection"), {}};
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(inspection._path.parent_path().parent_path(), inspection._profile.targetId,
                                           lifecycle))
        return {ConfigSaveState::kFailed, std::move(e), {}};
    auto result = inspection._snapshot.restoreBackupDetailed(
        inspection._path, "profile", {}, preservePrimary, fault, [&](const Config &file) {
            StoredContentProfile ignored;
            return decodeStoredProfile(file, inspection._profile.targetId, inspection._profile.profileId, ignored);
        });
    if (result.error)
        return result;
    auto next = inspection._profile;
    next.revision = inspection._snapshot.generation();
    inspection = {};
    out = std::move(next);
    return result;
}

Error recoverStoredContentProfile(const std::filesystem::path &root, std::string_view targetId,
                                  std::string_view profileId, StoredContentProfile &out) {
    ContentProfileRecovery inspection;
    if (Error e = inspectContentProfileRecovery(root, targetId, profileId, inspection))
        return e;
    return confirmContentProfileRecovery(inspection, out);
}

Error readSelectedContentProfile(const Config &config, const std::string &target, const std::filesystem::path &root,
                                 StoredContentProfile &out) {
    if (target.empty() || target == Config::kGlobalSection || Config::isEngineSection(target) ||
        !config.hasSection(target))
        return Error::fail("Invalid content target");
    const auto selected = config.get(target, "content.active_profile");
    if (selected.empty()) {
        // Embedded profiles are not silently treated as vanilla during migration.
        if (!config.has(target, "content.active_profile")) {
            for (const auto &[key, value] : config.values(target))
                if (key.starts_with("content.") && (key.ends_with(".schema") || key.ends_with(".mods") ||
                                                    key.ends_with(".official") || key.ends_with(".native")))
                    return Error::fail("Embedded content profile requires migration");
        }
        out = {};
        return Error::success();
    }
    const auto targetId = config.get(target, "content.target_id");
    for (const auto &other : config.targets())
        if (other != target && config.has(other, "content.target_id") &&
            config.get(other, "content.target_id") == targetId)
            return Error::fail("Duplicate content target identity");
    if (Error e = checkMigrationSelection(config, target, selected))
        return e;
    if (Error e = checkDraftProfileUse(root, targetId, selected))
        return e;
    return readStoredContentProfile(root, targetId, selected, out);
}

ContentSelection inspectContentSelection(const Config &config, const std::string &target,
                                         const std::filesystem::path &root, bool temporaryVanilla) {
    ContentSelection result;
    if (Error e = readSelectedContentProfile(config, target, root, result.profile)) {
        result.diagnostic = e.message;
        return result;
    }
    if (!result.profile.profileId.empty())
        result.state = ContentSelectionState::kSelected;
    else if (config.has(target, "content.active_profile"))
        result.state = ContentSelectionState::kExplicitVanilla;
    else
        result.state = ContentSelectionState::kFirstRun;
    if (temporaryVanilla) {
        result.profile.choices.enabledMods.clear();
        result.profile.choices.nativeMod.clear();
        result.profile.choices.resourceChoices.clear();
        result.profile.choices.translation.clear();
        result.profile.choices.subtitles.clear();
        result.state = ContentSelectionState::kTemporaryVanilla;
    }
    return result;
}

namespace {

Error checkMigrationSelection(const Config &config, const std::string &target, std::string_view profileId) {
    if (config.has(target, "content.retired." + std::string(profileId)))
        return Error::fail("Profile is retired; explicit reopening required");
    // Validate all operation keys and framed evidence before trusting a
    // completion marker. Duplicate ownership is never a launch authority.
    Config targetEvidence;
    for (const auto &[key, value] : config.values(target))
        targetEvidence.set(target, key, value);
    bool ignored = false;
    if (Error e = inspectEmbeddedModReferences(targetEvidence, profileId, ignored))
        return e;
    for (const auto &[key, value] : config.values(target)) {
        if (!key.starts_with("content.migration.") || !key.ends_with(".id") || value != profileId)
            continue;
        const auto state = config.get(target, key.substr(0, key.size() - 2) + "state");
        if (state != "complete")
            return Error::fail("Profile belongs to an incomplete migration");
    }
    return Error::success();
}

} // namespace

ContentMigrationObservation inspectContentMigration(const Config &config, const std::string &target,
                                                    std::string_view legacyId, const std::filesystem::path &root) {
    ContentMigrationObservation result;
    result.legacyId = legacyId;
    const auto blocked = [&](std::string message) {
        result.state = ContentMigrationState::kBlocked;
        result.diagnostic = std::move(message);
        return result;
    };
    if (!validTarget(config, target, std::string(legacyId)))
        return blocked("Invalid migration target or legacy ID");
    const auto operation = "content.migration." + std::string(legacyId) + ".";
    if (!config.has(target, operation + "state") && !config.has(target, operation + "id") &&
        !config.has(target, operation + "evidence"))
        return result;
    result.targetId = config.get(target, "content.target_id");
    result.profileId = config.get(target, operation + "id");
    result.evidence = config.get(target, operation + "evidence");
    const auto state = config.get(target, operation + "state");
    if (!validLocalContentId(result.targetId) || !validLocalContentId(result.profileId) || result.evidence.empty() ||
        (state != "reserved" && state != "complete" && state != "retained" && state != "abandoned"))
        return blocked("Invalid migration reservation");
    for (const auto &other : config.targets())
        if (other != target && config.get(other, "content.target_id") == result.targetId)
            return blocked("Duplicate target identity");
    std::filesystem::path path;
    if (Error e = contentProfilePath(root, result.targetId, result.profileId, path))
        return blocked(e.message);
    if (Error e = Config::checkNoPendingTransaction(path))
        return blocked(e.message);
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(path, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        return blocked("Cannot inspect migration profile");
    if (!ec && std::filesystem::exists(status)) {
        StoredContentProfile profile;
        if (Error e = readStoredContentProfile(root, result.targetId, result.profileId, profile))
            return blocked(e.message);
        result.revision = profile.revision;
    }
    if (state == "complete") {
        if (result.revision.empty())
            return blocked("Completed migration profile is missing");
        result.state = ContentMigrationState::kComplete;
    } else if (state == "abandoned") {
        if (!result.revision.empty())
            return blocked("Abandoned migration unexpectedly has a profile");
        result.state = ContentMigrationState::kAbandoned;
    } else if (state == "retained") {
        result.state = ContentMigrationState::kRetained;
    } else {
        result.state =
            result.revision.empty() ? ContentMigrationState::kReserved : ContentMigrationState::kProfileReady;
    }
    return result;
}

Error retainContentMigration(Config &config, const std::string &target, const std::filesystem::path &root,
                             const ContentMigrationObservation &expected) {
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, expected.targetId, lifecycle))
        return e;
    if (Error e = config.checkRecoverableSnapshot())
        return e;
    if (expected.state != ContentMigrationState::kReserved && expected.state != ContentMigrationState::kProfileReady)
        return Error::fail("Only incomplete migrations can be retained");
    if (inspectContentMigration(config, target, expected.legacyId, root) != expected)
        return Error::fail("Migration changed since inspection");
    if (config.get(target, "content.active_profile") == expected.profileId)
        return Error::fail("Cannot retain a selected migration");
    Config next = config;
    next.set(target, "content.migration." + expected.legacyId + ".state", "retained");
    if (Error e = next.saveRecoverable())
        return e;
    config = std::move(next);
    return Error::success();
}

Error reopenContentMigration(Config &config, const std::string &target, const std::filesystem::path &root,
                             const ContentMigrationObservation &expected) {
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, expected.targetId, lifecycle))
        return e;
    if (Error e = config.checkRecoverableSnapshot())
        return e;
    if (expected.state != ContentMigrationState::kRetained && expected.state != ContentMigrationState::kAbandoned)
        return Error::fail("Only retained or abandoned migrations can be reopened");
    if (inspectContentMigration(config, target, expected.legacyId, root) != expected)
        return Error::fail("Migration changed since inspection");
    if (config.has(target, "content.active_profile"))
        return Error::fail("Cannot reopen migration with an explicit selection");
    Config next = config;
    next.set(target, "content.migration." + expected.legacyId + ".state", "reserved");
    if (Error e = next.saveRecoverable())
        return e;
    config = std::move(next);
    return Error::success();
}

Error abandonEmptyContentMigration(Config &config, const std::string &target, const std::filesystem::path &root,
                                   const ContentMigrationObservation &expected) {
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, expected.targetId, lifecycle))
        return e;
    if (Error e = config.checkRecoverableSnapshot())
        return e;
    if ((expected.state != ContentMigrationState::kReserved && expected.state != ContentMigrationState::kRetained) ||
        !expected.revision.empty())
        return Error::fail("Only empty migration reservations can be abandoned");
    if (inspectContentMigration(config, target, expected.legacyId, root) != expected)
        return Error::fail("Migration changed since inspection");
    if (config.get(target, "content.active_profile") == expected.profileId)
        return Error::fail("Cannot abandon a selected migration");
    // Do not discard a previous generation or other recovery evidence.
    std::filesystem::path path;
    if (Error e = contentProfilePath(root, expected.targetId, expected.profileId, path))
        return e;
    for (const auto *suffix : {"", ".previous", ".transaction", ".lock"}) {
        auto entry = path;
        entry += suffix;
        std::error_code ec;
        const auto status = std::filesystem::symlink_status(entry, ec);
        if (ec == std::errc::no_such_file_or_directory)
            continue;
        if (ec || std::filesystem::exists(status))
            return Error::fail("Migration has recovery evidence; retain instead");
    }
    Config next = config;
    next.set(target, "content.migration." + expected.legacyId + ".state", "abandoned");
    if (Error e = next.saveRecoverable())
        return e;
    config = std::move(next);
    return Error::success();
}

Error activateStoredContentProfile(Config &config, const std::string &target, const std::filesystem::path &root,
                                   std::string_view profileId, std::string_view expectedRevision) {
    if (Error e = config.checkRecoverableSnapshot())
        return e;
    Config next = config;
    std::string targetId;
    if (Error e = ensureContentTargetIdentity(next, target, targetId))
        return e;
    ConfigOperationLock lifecycle;
    std::filesystem::path sample;
    if (Error e = contentProfilePath(root, targetId, std::string(32, '0'), sample))
        return e;
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(sample.parent_path(), ec);
    const bool absent = ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(status));
    if (ec && !absent)
        return Error::fail("Cannot inspect target lifecycle directory");
    const bool coordinated = !absent || !profileId.empty();
    if (coordinated) {
        if (Error e = acquireContentTargetLock(root, targetId, lifecycle))
            return e;
        if (Error e = config.checkRecoverableSnapshot())
            return e;
    } else if (!config.get(target, "content.active_profile").empty()) {
        return Error::fail("Selected profile directory missing; explicit recovery required");
    }
    if (!profileId.empty()) {
        if (Error e = checkMigrationSelection(config, target, profileId))
            return e;
        if (Error e = checkDraftProfileUse(root, targetId, profileId))
            return e;
        StoredContentProfile selected;
        if (Error e = readStoredContentProfile(root, targetId, profileId, selected))
            return e;
        if (expectedRevision.empty() || selected.revision != expectedRevision)
            return Error::fail("Selected profile changed since inspection");
    } else if (!expectedRevision.empty()) {
        return Error::fail("Vanilla selection has no profile revision");
    }
    if (coordinated)
        if (Error e = lifecycle.check())
            return e;
    next.set(target, "content.active_profile", std::string(profileId));
    if (Error e = next.saveRecoverable())
        return e;
    config = std::move(next);
    return Error::success();
}

Error listStoredContentProfiles(const std::filesystem::path &root, std::string_view targetId,
                                std::vector<StoredContentProfile> &out) {
    std::filesystem::path sample;
    if (Error e = contentProfilePath(root, targetId, std::string(32, '0'), sample))
        return e;
    std::error_code ec;
    std::filesystem::directory_iterator it(sample.parent_path(), ec);
    std::filesystem::directory_iterator end;
    if (ec)
        return Error::fail("Cannot enumerate target profile directory");
    std::vector<StoredContentProfile> profiles;
    for (; it != end; it.increment(ec)) {
        if (ec)
            return Error::fail("Cannot enumerate target profile directory");
        const auto raw = it->path().filename().u8string();
        const std::string name(raw.begin(), raw.end());
        if (!name.starts_with("profile-") || !name.ends_with(".ini"))
            continue;
        const auto id = name.substr(8, name.size() - 12);
        StoredContentProfile profile;
        if (Error e = readStoredContentProfile(root, targetId, id, profile))
            return e;
        profiles.push_back(std::move(profile));
    }
    if (ec)
        return Error::fail("Cannot enumerate target profile directory");
    std::stable_sort(profiles.begin(), profiles.end(),
                     [](const auto &a, const auto &b) { return a.profileId < b.profileId; });
    out = std::move(profiles);
    return Error::success();
}

Error inspectContentProfileInventory(const Config &config, const std::string &target, const std::filesystem::path &root,
                                     std::vector<ContentProfileInventoryEntry> &out) {
    const auto targetId = config.get(target, "content.target_id");
    if (!validTarget(config, target, "inventory") || !validLocalContentId(targetId))
        return Error::fail("Invalid profile inventory target");
    for (const auto &other : config.targets())
        if (other != target && config.get(other, "content.target_id") == targetId)
            return Error::fail("Duplicate profile inventory target identity");
    constexpr std::string_view kPrefix = "content.migration.";
    std::set<std::string> legacyIds;
    for (const auto &[key, value] : config.values(target)) {
        if (!key.starts_with(kPrefix))
            continue;
        const auto suffix = key.find_last_of('.');
        if (suffix == std::string::npos || suffix <= kPrefix.size() ||
            (key.substr(suffix) != ".id" && key.substr(suffix) != ".state" && key.substr(suffix) != ".evidence"))
            return Error::fail("Invalid migration inventory key");
        const auto legacyId = key.substr(kPrefix.size(), suffix - kPrefix.size());
        if (!validContentId(legacyId))
            return Error::fail("Invalid migration inventory identity");
        legacyIds.insert(legacyId);
    }
    std::map<std::string, ContentMigrationObservation> operations;
    for (const auto &legacyId : legacyIds) {
        auto operation = inspectContentMigration(config, target, legacyId, root);
        if (!validLocalContentId(operation.profileId) ||
            !operations.emplace(operation.profileId, std::move(operation)).second)
            return Error::fail("Ambiguous migration inventory identity");
    }
    std::filesystem::path sample;
    if (Error e = contentProfilePath(root, targetId, std::string(32, '0'), sample))
        return e;
    const auto directory = sample.parent_path();
    std::error_code ec;
    auto ancestor = directory.root_path();
    for (const auto &part : directory.relative_path()) {
        if (part == "." || part == "..")
            return Error::fail("Unsafe profile inventory path");
        ancestor /= part;
        const auto status = std::filesystem::symlink_status(ancestor, ec);
        if (ec == std::errc::no_such_file_or_directory) {
            if (ancestor != directory)
                return Error::fail("Missing profile inventory ancestor");
            ec.clear();
            break;
        }
        if (ec || !std::filesystem::is_directory(status) || !plainContentEntry(ancestor, status))
            return Error::fail("Unsafe profile inventory directory");
    }
    std::set<std::string> ids;
    std::set<std::string> recovery;
    for (const auto &[id, operation] : operations)
        ids.insert(id);
    const auto selected = config.get(target, "content.active_profile");
    if (!selected.empty()) {
        if (!validLocalContentId(selected))
            return Error::fail("Invalid selected profile identity");
        ids.insert(selected);
    }
    std::map<std::string, std::string> retired;
    constexpr std::string_view kRetirementPrefix = "content.retired.";
    for (const auto &[key, value] : config.values(target)) {
        if (!key.starts_with(kRetirementPrefix))
            continue;
        const auto id = key.substr(kRetirementPrefix.size());
        if (!validLocalContentId(id) || !validLocalContentId(value))
            return Error::fail("Invalid retired profile identity or revision");
        retired.emplace(id, value);
        ids.insert(id);
    }
    const bool exists = std::filesystem::exists(directory, ec);
    if (ec)
        return Error::fail("Cannot inspect profile inventory directory");
    if (exists) {
        std::filesystem::directory_iterator it(directory, ec);
        std::filesystem::directory_iterator end;
        size_t scanned = 0;
        for (; !ec && it != end; it.increment(ec)) {
            if (++scanned > 65536)
                return Error::fail("Profile inventory entry limit exceeded");
            const auto raw = it->path().filename().u8string();
            const std::string name(raw.begin(), raw.end());
            if (!name.starts_with("profile-"))
                continue;
            const auto id = name.substr(8, 32);
            if (!validLocalContentId(id))
                return Error::fail("Invalid profile inventory filename");
            const auto base = "profile-" + id + ".ini";
            if (name == base + ".lock")
                continue;
            if (name == base)
                ids.insert(id);
            else if (name == base + ".previous" || name == base + ".transaction" ||
                     name.starts_with(base + ".quarantine-")) {
                ids.insert(id);
                recovery.insert(id);
            } else {
                return Error::fail("Unexpected profile inventory filename");
            }
        }
        if (ec)
            return Error::fail("Cannot enumerate profile inventory directory");
    }
    if (ids.size() > 10000)
        return Error::fail("Profile inventory identity limit exceeded");
    std::vector<ContentProfileInventoryEntry> next;
    for (const auto &id : ids) {
        ContentProfileInventoryEntry entry;
        entry.profile.targetId = targetId;
        entry.profile.profileId = id;
        std::filesystem::path path;
        if (Error e = contentProfilePath(root, targetId, id, path))
            return e;
        const auto status = std::filesystem::symlink_status(path, ec);
        const bool absent = ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(status));
        if (!absent) {
            StoredContentProfile profile;
            if (Error e = readStoredContentProfile(root, targetId, id, profile))
                entry.diagnostic = e.message;
            else {
                entry.profile = std::move(profile);
                entry.primaryUsable = true;
            }
        }
        ec.clear();
        const auto operation = operations.find(id);
        if (operation != operations.end())
            entry.legacyId = operation->second.legacyId;
        if (!entry.primaryUsable) {
            if (absent && !recovery.contains(id) && id != selected && operation != operations.end()) {
                const auto state = operation->second.state;
                if (state == ContentMigrationState::kReserved)
                    entry.state = ContentProfileLifecycle::kReserved;
                else if (state == ContentMigrationState::kAbandoned)
                    entry.state = ContentProfileLifecycle::kAbandoned;
                else if (state == ContentMigrationState::kRetained)
                    entry.state = ContentProfileLifecycle::kRetainedMigration;
            }
            if (entry.state == ContentProfileLifecycle::kBlocked && entry.diagnostic.empty())
                entry.diagnostic = "Profile primary missing or recovery evidence requires inspection";
        } else {
            entry.state = id == selected ? ContentProfileLifecycle::kSelected : ContentProfileLifecycle::kInactive;
            if (operation != operations.end()) {
                const auto &observed = operation->second;
                if (observed.state == ContentMigrationState::kComplete && observed.revision == entry.profile.revision) {
                    // Completed operations are ordinary saved profiles.
                } else if (id == selected || observed.revision != entry.profile.revision) {
                    entry.state = ContentProfileLifecycle::kBlocked;
                    entry.diagnostic = "Selected or changed incomplete migration";
                } else if (observed.state == ContentMigrationState::kProfileReady) {
                    entry.state = ContentProfileLifecycle::kIncompleteMigration;
                } else if (observed.state == ContentMigrationState::kRetained) {
                    entry.state = ContentProfileLifecycle::kRetainedMigration;
                } else {
                    entry.state = ContentProfileLifecycle::kBlocked;
                    entry.diagnostic = observed.diagnostic;
                }
            }
        }
        if (const auto marker = retired.find(id); marker != retired.end()) {
            if (entry.primaryUsable && entry.state == ContentProfileLifecycle::kInactive &&
                entry.profile.revision == marker->second) {
                entry.state = ContentProfileLifecycle::kRetired;
            } else {
                entry.state = ContentProfileLifecycle::kBlocked;
                entry.diagnostic = "Retired profile evidence differs or is selected";
            }
        }
        next.push_back(std::move(entry));
    }
    out = std::move(next);
    return Error::success();
}

Error inspectEmbeddedModReferences(const Config &config, std::string_view localId, bool &referenced) {
    if (!validLocalContentId(localId))
        return Error::fail("Invalid embedded reference identity");
    if (Error e = config.checkRequiredFeatures())
        return e;
    bool found = false;
    for (const auto &target : config.targets()) {
        std::set<std::string> profiles;
        std::set<std::string> operations;
        for (const auto &[key, value] : config.values(target)) {
            if (!key.starts_with("content."))
                continue;
            const auto split = key.rfind('.');
            if (split < 7)
                continue;
            const auto field = key.substr(split + 1);
            if (split == 7) {
                if (field == "schema" || field == "mods" || field == "official" || field == "native")
                    return Error::fail("Embedded profile identity missing");
                continue;
            }
            constexpr std::string_view kMigrationPrefix = "content.migration.";
            if (key.starts_with(kMigrationPrefix)) {
                if (split <= kMigrationPrefix.size() || (field != "id" && field != "state" && field != "evidence"))
                    return Error::fail("Invalid embedded migration key");
                operations.insert(key.substr(kMigrationPrefix.size(), split - kMigrationPrefix.size()));
            } else if (field == "schema" || field == "mods" || field == "official" || field == "native") {
                profiles.insert(key.substr(8, split - 8));
            }
        }
        if (profiles.size() > 10000 || operations.size() > 10000)
            return Error::fail("Embedded reference inventory exceeds limit");
        for (const auto &id : profiles) {
            ContentProfile profile;
            if (Error e = loadContentProfile(config, target, id, profile))
                return e;
            if (std::find(profile.enabledMods.begin(), profile.enabledMods.end(), localId) != profile.enabledMods.end())
                found = true;
        }
        std::set<std::string> reservations;
        for (const auto &id : operations) {
            const auto key = "content.migration." + id + ".";
            const auto reserved = config.get(target, key + "id");
            const auto state = config.get(target, key + "state");
            const auto evidence = config.get(target, key + "evidence");
            if (!validContentId(id) || !validLocalContentId(reserved) || !reservations.insert(reserved).second ||
                (state != "reserved" && state != "complete" && state != "retained" && state != "abandoned"))
                return Error::fail("Invalid embedded migration reservation");
            std::string_view remaining(evidence);
            std::vector<std::string_view> fields;
            while (!remaining.empty()) {
                const auto colon = remaining.find(':');
                if (colon == std::string_view::npos || colon == 0 || colon > 20 || fields.size() >= 20004)
                    return Error::fail("Invalid migration reference framing");
                size_t length = 0;
                const auto parsed = std::from_chars(remaining.data(), remaining.data() + colon, length);
                if (parsed.ec != std::errc{} || parsed.ptr != remaining.data() + colon ||
                    length > remaining.size() - colon - 1)
                    return Error::fail("Invalid migration reference length");
                remaining.remove_prefix(colon + 1);
                fields.push_back(remaining.substr(0, length));
                remaining.remove_prefix(length);
            }
            if (fields.size() < 4 || (fields.size() - 4) % 2 != 0 || fields[0].empty())
                return Error::fail("Incomplete migration reference evidence");
            ContentProfile mapped;
            if (Error e = parseList(fields[1], mapped.enabledMods))
                return e;
            if (Error e = parseList(fields[2], mapped.officialContent))
                return e;
            mapped.nativeMod = fields[3];
            if (Error e = validateProfile(mapped))
                return e;
            for (const auto &mod : mapped.enabledMods) {
                if (!validLocalContentId(mod))
                    return Error::fail("Invalid mapped local identity");
                if (mod == localId)
                    found = true;
            }
            std::set<std::string_view> legacy;
            for (size_t i = 4; i < fields.size(); i += 2) {
                if (!validContentId(fields[i]) || !validLocalContentId(fields[i + 1]) ||
                    !legacy.insert(fields[i]).second)
                    return Error::fail("Invalid explicit migration mapping");
                if (fields[i + 1] == localId)
                    found = true;
            }
        }
    }
    referenced = found;
    return Error::success();
}

Error inspectStoredModReferences(const std::filesystem::path &root, std::string_view localId,
                                 std::vector<StoredModReference> &out) {
    if (!validLocalContentId(localId) || !root.is_absolute())
        return Error::fail("Invalid profile reference inventory request");
    for (const auto &part : root.relative_path())
        if (part == "." || part == "..")
            return Error::fail("Invalid profile inventory root");
    std::vector<StoredModReference> references;
    std::error_code ec;
    auto ancestor = root.root_path();
    for (const auto &part : root.relative_path()) {
        ancestor /= part;
        const auto status = std::filesystem::symlink_status(ancestor, ec);
        if (ec || !std::filesystem::is_directory(status) || !plainContentEntry(ancestor, status))
            return Error::fail("Unsafe profile inventory root ancestor");
    }
    std::filesystem::directory_iterator targets(root, ec);
    std::filesystem::directory_iterator end;
    if (ec)
        return Error::fail("Cannot enumerate profile inventory");
    size_t scanned = 0;
    for (; targets != end; targets.increment(ec)) {
        if (++scanned > 65536)
            return Error::fail("Reference inventory scan limit exceeded");
        if (ec)
            return Error::fail("Cannot enumerate profile inventory");
        const auto raw = targets->path().filename().u8string();
        const std::string name(raw.begin(), raw.end());
        if (!name.starts_with("target-"))
            continue;
        const auto targetId = name.substr(7);
        const auto status = targets->symlink_status(ec);
        if (ec || !validLocalContentId(targetId) || !std::filesystem::is_directory(status) ||
            !plainContentEntry(targets->path(), status))
            return Error::fail("Unsafe target directory in profile inventory");
        std::set<std::string> ids;
        std::filesystem::directory_iterator files(targets->path(), ec);
        if (ec)
            return Error::fail("Cannot enumerate target reference inventory");
        for (; files != end; files.increment(ec)) {
            if (++scanned > 65536)
                return Error::fail("Reference inventory scan limit exceeded");
            if (ec)
                return Error::fail("Cannot enumerate target reference inventory");
            const auto rawFile = files->path().filename().u8string();
            const std::string filename(rawFile.begin(), rawFile.end());
            if (filename.starts_with(".reluva-config-"))
                return Error::fail("Unresolved staging evidence blocks reference inventory");
            if (!filename.starts_with("profile-"))
                continue;
            if (filename.ends_with(".ini.transaction") || filename.find(".quarantine-") != std::string::npos)
                return Error::fail("Profile recovery evidence blocks reference inventory");
            if (filename.ends_with(".ini.lock"))
                continue;
            if (!filename.ends_with(".ini") && !filename.ends_with(".ini.previous"))
                return Error::fail("Unknown managed reference artifact");
            const auto id = filename.substr(8, 32);
            if (!validLocalContentId(id) ||
                (filename != "profile-" + id + ".ini" && filename != "profile-" + id + ".ini.previous"))
                return Error::fail("Invalid profile filename in reference inventory");
            ids.insert(id);
        }
        if (ec)
            return Error::fail("Cannot enumerate target reference inventory");
        for (const auto &id : ids) {
            std::filesystem::path path;
            if (Error e = contentProfilePath(root, targetId, id, path))
                return e;
            if (Error e = Config::checkNoPendingTransaction(path))
                return e;
            for (const bool previous : {false, true}) {
                auto generation = path;
                if (previous)
                    generation += ".previous";
                const auto entry = std::filesystem::symlink_status(generation, ec);
                if (ec == std::errc::no_such_file_or_directory) {
                    ec.clear();
                    continue;
                }
                if (ec)
                    return Error::fail("Cannot inspect profile reference generation");
                if (!std::filesystem::exists(entry))
                    continue;
                StoredContentProfile profile;
                if (previous) {
                    if (Error e = readStoredContentProfileBackup(root, targetId, id, profile))
                        return e;
                } else if (Error e = readStoredContentProfile(root, targetId, id, profile)) {
                    return e;
                }
                if (std::find(profile.choices.enabledMods.begin(), profile.choices.enabledMods.end(), localId) !=
                        profile.choices.enabledMods.end() ||
                    profile.choices.translation == localId)
                    references.push_back({targetId, id, previous});
            }
        }
    }
    if (ec)
        return Error::fail("Cannot enumerate profile inventory");
    out = std::move(references);
    return Error::success();
}

Error acquireContentTargetLock(const std::filesystem::path &root, std::string_view targetId,
                               ConfigOperationLock &lock) {
    std::filesystem::path sample;
    if (Error e = contentProfilePath(root, targetId, std::string(32, '0'), sample))
        return e;
    const auto directory = sample.parent_path();
    auto ancestor = directory.root_path();
    for (const auto &part : directory.relative_path()) {
        ancestor /= part;
        std::error_code ec;
        const auto status = std::filesystem::symlink_status(ancestor, ec);
        if (ec || !std::filesystem::is_directory(status) || !plainContentEntry(ancestor, status))
            return Error::fail("Unsafe target lifecycle lock directory");
    }
    return lock.acquire(directory / "content-lifecycle");
}

Error collectOccupiedProfileIds(const std::filesystem::path &root, std::string_view targetId, const Config *config,
                                std::set<std::string> &out) {
    std::set<std::string> next;
    if (Error e = collectDraftProfileReservations(root, targetId, next))
        return e;
    std::filesystem::path sample;
    if (Error e = contentProfilePath(root, targetId, std::string(32, '0'), sample))
        return e;
    std::error_code ec;
    std::filesystem::directory_iterator it(sample.parent_path(), ec);
    std::filesystem::directory_iterator end;
    size_t scanned = 0;
    for (; !ec && it != end; it.increment(ec)) {
        if (++scanned > 65536)
            return Error::fail("Profile identity scan limit exceeded");
        const auto raw = it->path().filename().u8string();
        const std::string name(raw.begin(), raw.end());
        if (!name.starts_with("profile-"))
            continue;
        const auto id = name.substr(8, 32);
        if (!validLocalContentId(id))
            return Error::fail("Invalid occupied profile identity");
        next.insert(id);
    }
    if (ec)
        return Error::fail("Cannot inspect occupied profile identities");
    if (config) {
        bool found = false;
        for (const auto &target : config->targets()) {
            if (config->get(target, "content.target_id") != targetId)
                continue;
            if (found)
                return Error::fail("Duplicate target identity in reservation inventory");
            found = true;
            for (const auto &[key, value] : config->values(target)) {
                if (key.starts_with("content.retired.")) {
                    const auto id = key.substr(std::string_view("content.retired.").size());
                    if (!validLocalContentId(id) || !validLocalContentId(value))
                        return Error::fail("Invalid retirement reservation");
                    next.insert(id);
                    continue;
                }
                if (key != "content.active_profile" && !(key.starts_with("content.migration.") && key.ends_with(".id")))
                    continue;
                if (value.empty() && key == "content.active_profile")
                    continue;
                if (!validLocalContentId(value))
                    return Error::fail("Invalid saved profile reservation identity");
                next.insert(value);
            }
        }
        if (!found)
            return Error::fail("Target identity not found in reservation inventory");
    }
    out = std::move(next);
    return Error::success();
}

namespace {

Error createProfileWithReservations(const std::filesystem::path &root, std::string_view targetId, std::string_view name,
                                    const ContentProfile &choices, const Config *config,
                                    const ConfigOperationLock &lifecycle, StoredContentProfile &out) {
    StoredContentProfile next;
    next.targetId = targetId;
    next.name = name;
    next.choices = choices;
    std::set<std::string> ids;
    if (Error e = collectOccupiedProfileIds(root, targetId, config, ids))
        return e;
    if (Error e = allocateContentIdentity(next.profileId, [&](std::string_view candidate, bool &occupied) {
            occupied = ids.contains(std::string(candidate));
            return Error::success();
        }))
        return e;
    if (config)
        if (Error e = config->checkRecoverableSnapshot())
            return e;
    if (Error e = lifecycle.check())
        return e;
    if (Error e = writeStoredContentProfile(root, next))
        return e;
    out = std::move(next);
    return Error::success();
}

} // namespace

Error createStoredContentProfile(const std::filesystem::path &root, std::string_view targetId, std::string_view name,
                                 const ContentProfile &choices, StoredContentProfile &out) {
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, targetId, lifecycle))
        return e;
    return createProfileWithReservations(root, targetId, name, choices, nullptr, lifecycle, out);
}

Error createTargetContentProfile(const Config &config, const std::string &target, const std::filesystem::path &root,
                                 std::string_view name, const ContentProfile &choices, StoredContentProfile &out) {
    if (Error e = config.checkRecoverableSnapshot())
        return e;
    if (!validTarget(config, target, "profile"))
        return Error::fail("Invalid profile creation target");
    const auto targetId = config.get(target, "content.target_id");
    if (!validLocalContentId(targetId))
        return Error::fail("Stable target identity required");
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, targetId, lifecycle))
        return e;
    if (Error e = config.checkRecoverableSnapshot())
        return e;
    std::vector<ContentProfileInventoryEntry> inventory;
    if (Error e = inspectContentProfileInventory(config, target, root, inventory))
        return e;
    return createProfileWithReservations(root, targetId, name, choices, &config, lifecycle, out);
}

Error duplicateStoredContentProfile(const std::filesystem::path &root, const StoredContentProfile &source,
                                    std::string_view name, StoredContentProfile &out) {
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, source.targetId, lifecycle))
        return e;
    if (Error e = checkDraftProfileUse(root, source.targetId, source.profileId))
        return e;
    StoredContentProfile current;
    if (Error e = readStoredContentProfile(root, source.targetId, source.profileId, current))
        return e;
    if (current.revision != source.revision)
        return Error::fail("Source profile changed since load");
    if (Error e = lifecycle.check())
        return e;
    return createProfileWithReservations(root, current.targetId, name, current.choices, nullptr, lifecycle, out);
}

namespace {

Error inspectMutableTargetProfile(const Config &config, const std::string &target, const std::filesystem::path &root,
                                  const StoredContentProfile &expected, StoredContentProfile &out) {
    if (Error e = config.checkRecoverableSnapshot())
        return e;
    if (expected.revision.empty() || config.get(target, "content.target_id") != expected.targetId)
        return Error::fail("Current target-owned profile revision required");
    if (Error e = checkDraftProfileUse(root, expected.targetId, expected.profileId))
        return e;
    std::vector<ContentProfileInventoryEntry> inventory;
    if (Error e = inspectContentProfileInventory(config, target, root, inventory))
        return e;
    for (const auto &entry : inventory) {
        if (entry.profile.profileId != expected.profileId)
            continue;
        if (!entry.primaryUsable ||
            (entry.state != ContentProfileLifecycle::kInactive && entry.state != ContentProfileLifecycle::kSelected))
            return Error::fail("Profile lifecycle requires explicit recovery");
        if (entry.profile.revision != expected.revision)
            return Error::fail("Profile changed since inspection");
        if (Error e = config.checkRecoverableSnapshot())
            return e;
        out = entry.profile;
        return Error::success();
    }
    return Error::fail("Profile not found in target inventory");
}

} // namespace

ConfigSaveResult renameTargetContentProfile(const Config &config, const std::string &target,
                                            const std::filesystem::path &root, const StoredContentProfile &expected,
                                            std::string_view name, StoredContentProfile &out,
                                            const ConfigSaveFault &fault) {
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, expected.targetId, lifecycle))
        return {ConfigSaveState::kFailed, std::move(e)};
    StoredContentProfile next;
    if (Error e = inspectMutableTargetProfile(config, target, root, expected, next))
        return {ConfigSaveState::kFailed, std::move(e)};
    next.name = name;
    if (Error e = lifecycle.check())
        return {ConfigSaveState::kFailed, std::move(e)};
    auto result = writeStoredContentProfileDetailed(root, next, fault);
    if (result.state == ConfigSaveState::kCommitted)
        out = std::move(next);
    return result;
}

namespace {

ConfigSaveResult changeProfileRetirement(Config &config, const std::string &target, const std::filesystem::path &root,
                                         const StoredContentProfile &expected, bool retire,
                                         const ConfigSaveFault &fault) {
    const auto failed = [](Error error) { return ConfigSaveResult{ConfigSaveState::kFailed, std::move(error)}; };
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, expected.targetId, lifecycle))
        return failed(std::move(e));
    if (Error e = config.checkRecoverableSnapshot())
        return failed(std::move(e));
    if (expected.revision.empty() || config.get(target, "content.target_id") != expected.targetId)
        return failed(Error::fail("Current target-owned profile required"));
    if (Error e = checkDraftProfileUse(root, expected.targetId, expected.profileId))
        return failed(std::move(e));
    std::vector<ContentProfileInventoryEntry> inventory;
    if (Error e = inspectContentProfileInventory(config, target, root, inventory))
        return failed(std::move(e));
    const auto entry = std::find_if(inventory.begin(), inventory.end(),
                                    [&](const auto &item) { return item.profile.profileId == expected.profileId; });
    if (entry == inventory.end() || !entry->primaryUsable || entry->profile.revision != expected.revision ||
        entry->state != (retire ? ContentProfileLifecycle::kInactive : ContentProfileLifecycle::kRetired))
        return failed(Error::fail("Profile lifecycle or revision changed"));
    Config next = config;
    const auto key = "content.retired." + expected.profileId;
    if (retire)
        next.set(target, key, expected.revision);
    else
        next.unset(target, key);
    if (Error e = lifecycle.check())
        return failed(std::move(e));
    auto result = next.saveRecoverableDetailed(fault);
    if (result.state == ConfigSaveState::kCommitted)
        config = std::move(next);
    return result;
}

} // namespace

ConfigSaveResult retireTargetContentProfile(Config &config, const std::string &target,
                                            const std::filesystem::path &root, const StoredContentProfile &expected,
                                            const ConfigSaveFault &fault) {
    return changeProfileRetirement(config, target, root, expected, true, fault);
}

ConfigSaveResult reopenRetiredContentProfile(Config &config, const std::string &target,
                                             const std::filesystem::path &root, const StoredContentProfile &expected,
                                             const ConfigSaveFault &fault) {
    return changeProfileRetirement(config, target, root, expected, false, fault);
}

Error duplicateTargetContentProfile(const Config &config, const std::string &target, const std::filesystem::path &root,
                                    const StoredContentProfile &expected, std::string_view name,
                                    StoredContentProfile &out) {
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, expected.targetId, lifecycle))
        return e;
    StoredContentProfile current;
    if (Error e = inspectMutableTargetProfile(config, target, root, expected, current))
        return e;
    return createProfileWithReservations(root, current.targetId, name, current.choices, &config, lifecycle, out);
}

Error migrateContentProfile(Config &config, const std::string &target, const std::string &legacyId,
                            const std::filesystem::path &root, const std::string &displayName,
                            const std::map<std::string, std::string> &localIds, StoredContentProfile &out,
                            const ConfigSaveFault &activationFault) {
    if (!validTarget(config, target, legacyId) || config.get(target, prefix(legacyId) + "schema") != "1")
        return Error::fail("Existing embedded profile required");
    if (displayName.empty())
        return Error::fail("Profile display name required");
    ContentProfile choices;
    if (Error e = loadContentProfile(config, target, legacyId, choices))
        return e;
    // Legacy folder/package IDs are not installed-copy identities.
    for (auto &id : choices.enabledMods) {
        const auto it = localIds.find(id);
        if (it == localIds.end() || !validLocalContentId(it->second))
            return Error::fail("Explicit local mod mapping required: " + id);
        id = it->second;
    }
    if (!choices.nativeMod.empty()) {
        const auto it = localIds.find(choices.nativeMod);
        if (it == localIds.end())
            return Error::fail("Explicit native mod mapping required");
        choices.nativeMod = it->second;
    }
    if (Error e = validateProfile(choices))
        return e;
    if (!config.has(target, "content.target_id"))
        return Error::fail("Allocate target identity and prepare profile directory before migration");
    if (Error e = config.checkRecoverableSnapshot())
        return e;
    Config next = config;
    StoredContentProfile profile;
    if (Error e = ensureContentTargetIdentity(next, target, profile.targetId))
        return e;
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, profile.targetId, lifecycle))
        return e;
    if (Error e = config.checkRecoverableSnapshot())
        return e;
    const auto operation = "content.migration." + legacyId + ".";
    // Length framing binds the exact ordered choices and explicit mapping.
    std::string evidence;
    const auto append = [&](std::string_view value) {
        evidence += std::to_string(value.size()) + ":";
        evidence += value;
    };
    append(displayName);
    append(joinList(choices.enabledMods));
    append(joinList(choices.officialContent));
    append(choices.nativeMod);
    for (const auto &[legacy, local] : localIds) {
        if (!validContentId(legacy) || !validLocalContentId(local))
            return Error::fail("Invalid explicit migration mapping");
        append(legacy);
        append(local);
    }
    const auto state = config.get(target, operation + "state");
    const auto reserved = config.get(target, operation + "id");
    if (state.empty() && !config.has(target, operation + "state") && !config.has(target, operation + "id") &&
        !config.has(target, operation + "evidence")) {
        if (config.has(target, "content.active_profile"))
            return Error::fail("Migration cannot replace an existing explicit selection");
        std::set<std::string> ids;
        if (Error e = collectOccupiedProfileIds(root, profile.targetId, &config, ids))
            return e;
        if (Error e = allocateContentIdentity(profile.profileId, [&](std::string_view candidate, bool &exists) {
                exists = ids.contains(std::string(candidate));
                return Error::success();
            }))
            return e;
        if (Error e = lifecycle.check())
            return e;
        next.set(target, operation + "id", profile.profileId);
        next.set(target, operation + "state", "reserved");
        next.set(target, operation + "evidence", evidence);
        if (Error e = next.saveRecoverable())
            return e;
        config = next;
    } else {
        if ((state != "reserved" && state != "complete") || !validLocalContentId(reserved) ||
            config.get(target, operation + "evidence") != evidence)
            return Error::fail("Migration reservation differs; explicit reconciliation required");
        profile.profileId = reserved;
        if (state == "reserved" && config.has(target, "content.active_profile"))
            return Error::fail("Selection changed during migration");
    }
    std::set<std::string> draftReservations;
    if (Error e = collectDraftProfileReservations(root, profile.targetId, draftReservations))
        return e;
    if (draftReservations.contains(profile.profileId))
        return Error::fail("Migration profile identity belongs to an import draft");
    if (config.has(target, "content.retired." + profile.profileId))
        return Error::fail("Migration profile is retired; explicit reopening required");
    for (const auto &[key, value] : config.values(target))
        if (key.starts_with("content.migration.") && key.ends_with(".id") && key != operation + "id" &&
            value == profile.profileId)
            return Error::fail("Ambiguous embedded migration reservation");
    if (Error e = config.checkRecoverableSnapshot())
        return e;
    if (Error e = lifecycle.check())
        return e;
    profile.name = displayName;
    profile.choices = choices;
    std::filesystem::path path;
    if (Error e = contentProfilePath(root, profile.targetId, profile.profileId, path))
        return e;
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(path, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        return Error::fail("Cannot inspect reserved profile");
    if (!ec && std::filesystem::exists(status)) {
        StoredContentProfile existing;
        if (Error e = readStoredContentProfile(root, profile.targetId, profile.profileId, existing))
            return e;
        if (state != "complete" && (existing.name != profile.name || existing.choices != choices))
            return Error::fail("Reserved profile differs from migration evidence");
        profile = std::move(existing);
    } else {
        if (state == "complete")
            return Error::fail("Completed migration profile is missing");
        if (Error e = lifecycle.check())
            return e;
        if (Error e = writeStoredContentProfile(root, profile))
            return e;
    }
    if (state == "complete") {
        // Idempotent completion must never reactivate an intentionally deselected profile.
        out = std::move(profile);
        return Error::success();
    }
    StoredContentProfile verified;
    if (Error e = readStoredContentProfile(root, profile.targetId, profile.profileId, verified))
        return e;
    if (verified.revision != profile.revision)
        return Error::fail("Migration profile changed before activation");
    if (Error e = lifecycle.check())
        return e;
    next = config;
    next.set(target, "content.active_profile", profile.profileId);
    next.set(target, operation + "state", "complete");
    const auto publication = next.saveRecoverableDetailed(activationFault);
    if (publication.state != ConfigSaveState::kCommitted)
        return Error::fail(publication.error.message + "; reserved migrated profile: " + profile.profileId);
    config = std::move(next);
    out = std::move(profile);
    return Error::success();
}

Error validateOfficialChanges(const OfficialContent &item) {
    std::set<std::string> deletions;
    for (const auto &name : item.deletions)
        if (!validContentDeletion(name) || !deletions.insert(normalizeArchiveName(name)).second)
            return Error::fail("Invalid official deletion: " + item.id + ": " + name);
    std::set<std::string> sources;
    std::set<std::string> targets;
    for (const auto &[from, to] : item.renames) {
        const auto source = normalizeArchiveName(from);
        const auto target = normalizeArchiveName(to);
        if (!validContentName(from) || !validContentName(to) || source == target ||
            contentDeletionHides(deletions, source) || contentDeletionHides(deletions, target) ||
            !sources.insert(source).second || !targets.insert(target).second)
            return Error::fail("Invalid official rename: " + item.id + ": " + from);
    }
    for (const auto &[role, name] : item.executables)
        if (!validContentId(role) || !validContentName(name))
            return Error::fail("Invalid official executable: " + item.id + ": " + role);
    return Error::success();
}

Error validateOfficialReleaseGraph(const OfficialReleaseGraph &graph) {
    if (graph.releases.size() > 10000 || graph.transitions.size() > 10000)
        return Error::fail("Official graph exceeds limit");
    std::map<std::string, size_t> releases;
    for (size_t i = 0; i < graph.releases.size(); ++i) {
        const auto &release = graph.releases[i];
        if (!validContentId(release.id) || !releases.emplace(release.id, i).second)
            return Error::fail("Invalid or duplicate official release");
        if ((!release.edition.empty() && !validContentId(release.edition)) ||
            (!release.language.empty() && !validContentId(release.language)))
            return Error::fail("Invalid official release metadata");
        if (Error e = validateIds(release.components))
            return e;
    }
    std::set<std::string> layers;
    std::vector<size_t> incoming(releases.size(), 0);
    std::vector<std::vector<size_t>> edges(releases.size());
    for (const auto &transition : graph.transitions) {
        if (!validContentId(transition.id) || !layers.insert(transition.id).second)
            return Error::fail("Invalid or duplicate official transition");
        const auto source = releases.find(transition.sourceRelease);
        const auto target = releases.find(transition.resultRelease);
        if (source == releases.end() || target == releases.end())
            return Error::fail("Unknown official transition endpoint");
        if (transition.kind != ContentKind::kOfficialPatch && transition.kind != ContentKind::kOfficialExpansion)
            return Error::fail("Invalid official transition kind");
        if (Error e = validateOfficialChanges(transition))
            return e;
        edges[source->second].push_back(target->second);
        ++incoming[target->second];
    }
    std::vector<size_t> ready;
    for (size_t i = 0; i < incoming.size(); ++i)
        if (incoming[i] == 0)
            ready.push_back(i);
    for (size_t i = 0; i < ready.size(); ++i)
        for (const auto target : edges[ready[i]])
            if (--incoming[target] == 0)
                ready.push_back(target);
    if (ready.size() != releases.size())
        return Error::fail("Official release graph contains a cycle");
    return Error::success();
}

Error reachableOfficialReleases(const OfficialReleaseGraph &graph, std::string_view base,
                                std::vector<std::string> &out) {
    if (Error e = validateOfficialReleaseGraph(graph))
        return e;
    if (std::none_of(graph.releases.begin(), graph.releases.end(),
                     [&](const auto &release) { return release.id == base; }))
        return Error::fail("Unknown official base release");
    std::map<std::string, std::vector<std::string>> edges;
    for (const auto &transition : graph.transitions)
        edges[transition.sourceRelease].push_back(transition.resultRelease);
    std::set<std::string> seen{std::string(base)};
    std::vector<std::string> pending{std::string(base)};
    for (size_t i = 0; i < pending.size(); ++i)
        for (const auto &target : edges[pending[i]])
            if (seen.insert(target).second)
                pending.push_back(target);
    out.assign(seen.begin(), seen.end());
    return Error::success();
}

namespace {

Error searchOfficialConfigurations(const OfficialReleaseGraph &graph, std::string_view base, std::string_view target,
                                   const std::vector<std::string> &available,
                                   std::vector<OfficialReleaseConfiguration> &out) {
    if (Error e = validateOfficialReleaseGraph(graph))
        return e;
    if (Error e = validateIds(available))
        return e;
    const auto known = [&](std::string_view id) {
        return std::any_of(graph.releases.begin(), graph.releases.end(),
                           [&](const auto &release) { return release.id == id; });
    };
    if (!known(base) || (!target.empty() && !known(target)))
        return Error::fail("Unknown official reconstruction endpoint");
    std::map<std::string, const OfficialContent *> layers;
    for (const auto &layer : graph.transitions)
        layers.emplace(layer.id, &layer);
    std::map<std::string, std::vector<const OfficialContent *>> edges;
    std::set<std::string> verified(available.begin(), available.end());
    for (const auto &id : verified) {
        const auto it = layers.find(id);
        if (it == layers.end())
            return Error::fail("Unknown available official layer: " + id);
        edges[it->second->sourceRelease].push_back(it->second);
    }
    // Validate the full catalog, including unavailable layers.
    std::string initial(base);
    std::vector<OfficialContent> checked;
    if (Error e = resolveOfficial(ContentProfile{}, graph.transitions, initial, checked))
        return e;
    for (const auto &layer : graph.transitions) {
        for (const auto &id : layer.required)
            if (!layers.count(id) || id == layer.id)
                return Error::fail("Invalid official requirement: " + id);
        for (const auto &id : layer.conflicts)
            if (!layers.count(id) || id == layer.id)
                return Error::fail("Invalid official conflict: " + id);
    }
    struct Candidate {
        std::string release;
        std::vector<std::string> path;
    };
    std::vector<Candidate> pending{{std::string(base), {}}};
    size_t work = 0;
    std::map<std::string, OfficialReleaseConfiguration> found;
    std::map<std::string, const OfficialRelease *> identities;
    for (const auto &release : graph.releases)
        identities.emplace(release.id, &release);
    for (size_t i = 0; i < pending.size(); ++i) {
        const auto current = std::move(pending[i]);
        if (!found.count(current.release) && (target.empty() || current.release == target)) {
            ContentProfile profile;
            profile.officialContent = current.path;
            std::string release(base);
            std::vector<OfficialContent> result;
            if (Error e = resolveOfficial(profile, graph.transitions, release, result))
                return e;
            found.emplace(current.release,
                          OfficialReleaseConfiguration{*identities.at(current.release), std::move(result)});
            if (!target.empty())
                break;
        }
        for (const auto *layer : edges[current.release]) {
            if (++work > 100000 || pending.size() >= 10000 || current.path.size() >= 256)
                return Error::fail("Official reconstruction search exceeds limit");
            const auto contains = [&](const std::string &id) {
                return std::find(current.path.begin(), current.path.end(), id) != current.path.end();
            };
            if (!std::all_of(layer->required.begin(), layer->required.end(), contains) ||
                std::any_of(layer->conflicts.begin(), layer->conflicts.end(), contains))
                continue;
            bool conflict = false;
            for (const auto &id : current.path) {
                const auto &prior = layers.at(id)->conflicts;
                if (std::find(prior.begin(), prior.end(), layer->id) != prior.end()) {
                    conflict = true;
                    break;
                }
            }
            if (conflict)
                continue;
            auto path = current.path;
            path.push_back(layer->id);
            pending.push_back({layer->resultRelease, std::move(path)});
        }
    }
    if (!target.empty() && found.empty())
        return Error::fail("No reconstructable official release path");
    std::vector<OfficialReleaseConfiguration> result;
    for (auto &entry : found)
        result.push_back(std::move(entry.second));
    out = std::move(result);
    return Error::success();
}

} // namespace

Error reconstructOfficialRelease(const OfficialReleaseGraph &graph, std::string_view base, std::string_view target,
                                 const std::vector<std::string> &available, std::vector<OfficialContent> &out) {
    if (target.empty())
        return Error::fail("Missing official target release");
    std::vector<OfficialReleaseConfiguration> result;
    if (Error e = searchOfficialConfigurations(graph, base, target, available, result))
        return e;
    out = std::move(result.front().layers);
    return Error::success();
}

Error enumerateOfficialConfigurations(const OfficialReleaseGraph &graph, std::string_view base,
                                      const std::vector<std::string> &available,
                                      std::vector<OfficialReleaseConfiguration> &out) {
    return searchOfficialConfigurations(graph, base, "", available, out);
}

Error proposeOfficialConfiguration(const OfficialReleaseGraph &graph, const OfficialInstallationEvidence &evidence,
                                   std::string_view target, OfficialConfigurationProposal &out) {
    const auto validToken = [](const std::string &token) {
        return !token.empty() && token.size() <= 4096 && token.find('\0') == std::string::npos;
    };
    if (!validToken(evidence.installationToken) || evidence.layerTokens.size() > 10000)
        return Error::fail("Invalid official installation evidence");
    std::vector<std::string> available;
    for (const auto &[id, token] : evidence.layerTokens) {
        if (!validContentId(id) || !validToken(token))
            return Error::fail("Invalid official layer evidence");
        available.push_back(id);
    }
    OfficialConfigurationProposal next;
    if (Error e = reconstructOfficialRelease(graph, evidence.baseRelease, target, available, next.configuration.layers))
        return e;
    const auto release = std::find_if(graph.releases.begin(), graph.releases.end(),
                                      [&](const auto &entry) { return entry.id == target; });
    if (release == graph.releases.end())
        return Error::fail("Unknown official proposal release");
    next.configuration.release = *release;
    next.evidence = evidence;
    out = std::move(next);
    return Error::success();
}

Error recheckOfficialConfiguration(const OfficialReleaseGraph &graph, const OfficialInstallationEvidence &current,
                                   const OfficialConfigurationProposal &proposal) {
    if (current != proposal.evidence)
        return Error::fail("Official installation evidence changed");
    OfficialConfigurationProposal next;
    if (Error e = proposeOfficialConfiguration(graph, current, proposal.configuration.release.id, next))
        return e;
    if (next.configuration != proposal.configuration)
        return Error::fail("Official configuration changed");
    return Error::success();
}

Error validateOfficialConfigurationChoice(const OfficialReleaseGraph &graph,
                                          const OfficialInstallationEvidence &current,
                                          const OfficialConfigurationProposal &proposal,
                                          const ContentProfile &profile) {
    if (Error e = recheckOfficialConfiguration(graph, current, proposal))
        return e;
    if (Error e = validateProfile(profile))
        return e;
    std::vector<std::string> expected;
    for (const auto &layer : proposal.configuration.layers)
        expected.push_back(layer.id);
    if (profile.officialContent != expected)
        return Error::fail("Official profile choice differs from reviewed proposal");
    return Error::success();
}

Error inspectContentCompatibility(const EffectiveGameCompatibility &effective,
                                  const ContentCompatibilityRequirements &requirements,
                                  std::vector<ContentCompatibilityDiagnostic> &out) {
    for (const auto *id : {&effective.engine, &effective.game, &effective.release.id})
        if (!validContentId(*id))
            return Error::fail("Invalid effective game identity");
    for (const auto *id :
         {&effective.release.edition, &effective.release.language, &requirements.engine, &requirements.game})
        if (!id->empty() && !validContentId(*id))
            return Error::fail("Invalid compatibility identity");
    for (const auto *ids :
         {&effective.release.components, &effective.capabilities, &requirements.releases, &requirements.editions,
          &requirements.languages, &requirements.components, &requirements.capabilities})
        if (Error e = validateIds(*ids))
            return e;
    std::vector<ContentCompatibilityDiagnostic> result;
    const auto alternatives = [&](CompatibilityDimension dimension, const std::vector<std::string> &expected,
                                  const std::string &observed) {
        if (!expected.empty() && std::find(expected.begin(), expected.end(), observed) == expected.end())
            result.push_back({dimension, expected, observed});
    };
    const auto required = [&](CompatibilityDimension dimension, const std::vector<std::string> &expected,
                              const std::vector<std::string> &observed) {
        for (const auto &id : expected)
            if (std::find(observed.begin(), observed.end(), id) == observed.end())
                result.push_back({dimension, {id}, ""});
    };
    if (!requirements.engine.empty())
        alternatives(CompatibilityDimension::kEngine, {requirements.engine}, effective.engine);
    if (!requirements.game.empty())
        alternatives(CompatibilityDimension::kGame, {requirements.game}, effective.game);
    alternatives(CompatibilityDimension::kRelease, requirements.releases, effective.release.id);
    alternatives(CompatibilityDimension::kEdition, requirements.editions, effective.release.edition);
    alternatives(CompatibilityDimension::kLanguage, requirements.languages, effective.release.language);
    required(CompatibilityDimension::kComponent, requirements.components, effective.release.components);
    required(CompatibilityDimension::kCapability, requirements.capabilities, effective.capabilities);
    out = std::move(result);
    return Error::success();
}

Error inspectModCompatibility(const EffectiveGameCompatibility &effective, const ModInfo &mod,
                              std::vector<ContentCompatibilityDiagnostic> &out) {
    return inspectContentCompatibility(
        effective, {mod.engine, mod.game, mod.releases, mod.editions, mod.languages, mod.components, mod.capabilities},
        out);
}

CompatibilitySeverity compatibilitySeverity(CompatibilityDimension dimension) {
    switch (dimension) {
    case CompatibilityDimension::kRelease:
    case CompatibilityDimension::kEdition:
    case CompatibilityDimension::kLanguage:
    case CompatibilityDimension::kComponent:
        return CompatibilitySeverity::kWarning;
    default:
        return CompatibilitySeverity::kBlocked;
    }
}

Error prepareModCompatibilityReview(const EffectiveGameCompatibility &effective, const ModInfo &mod,
                                    ModCompatibilityReview &out) {
    if (!validContentId(mod.id))
        return Error::fail("Invalid reviewed mod identity");
    ModCompatibilityReview next{effective, mod, {}};
    if (Error e = inspectModCompatibility(effective, mod, next.diagnostics))
        return e;
    out = std::move(next);
    return Error::success();
}

Error acceptModCompatibilityReview(const EffectiveGameCompatibility &effective, const ModInfo &mod,
                                   const ModCompatibilityReview &accepted) {
    ModCompatibilityReview current;
    if (Error e = prepareModCompatibilityReview(effective, mod, current))
        return e;
    if (current != accepted)
        return Error::fail("Compatibility review evidence changed");
    for (const auto &diagnostic : current.diagnostics)
        if (compatibilitySeverity(diagnostic.dimension) == CompatibilitySeverity::kBlocked)
            return Error::fail("Compatibility review contains a hard failure");
    return Error::success();
}

namespace {

Error reviewFailure(ReviewFailure *failure, ReviewFailureCode code, const std::string &message,
                    const std::string &localId = {}, const RegisteredFailure &group = {}) {
    if (failure)
        *failure = {code, group, localId};
    return Error::fail(message);
}

} // namespace

Error prepareRegisteredGroupReview(const EffectiveGameCompatibility &effective,
                                   const std::vector<RegisteredModObservation> &observations,
                                   const std::vector<std::string> &selected, RegisteredGroupReview &out,
                                   ReviewFailure *failure) {
    if (failure)
        *failure = {};
    std::vector<ContentCompatibilityDiagnostic> checked;
    if (Error e = inspectContentCompatibility(effective, {}, checked))
        return reviewFailure(failure, ReviewFailureCode::kInvalidCompatibility, e.message);
    const auto resolution = resolveRegisteredModGroup(observations, selected, effective.engine, effective.game);
    if (resolution.state == RegisteredResolutionState::kBlocked)
        return reviewFailure(failure, ReviewFailureCode::kRegisteredGroup, resolution.diagnostic,
                             resolution.failure.localId, resolution.failure);
    RegisteredGroupReview next;
    next.effective = effective;
    next.requestedOrder = selected;
    next.proposedOrder = resolution.order;
    next.catalog = resolution.catalog;
    next.advice = resolution.advice;
    for (const auto &id : selected) {
        const auto row = std::find_if(observations.begin(), observations.end(),
                                      [&](const auto &entry) { return entry.record.id == id; });
        if (row == observations.end())
            return reviewFailure(failure, ReviewFailureCode::kChangedEvidence, "Missing reviewed registered copy", id);
        next.selectedEvidence.push_back(*row);
        ModCompatibilityReview review;
        if (Error e = prepareModCompatibilityReview(effective, row->observed, review))
            return reviewFailure(failure, ReviewFailureCode::kInvalidCompatibility, e.message, id);
        next.compatibility.push_back(std::move(review));
    }
    out = std::move(next);
    return Error::success();
}

Error acceptRegisteredGroupReview(const EffectiveGameCompatibility &effective,
                                  const std::vector<RegisteredModObservation> &observations,
                                  const std::vector<std::string> &selected,
                                  const std::vector<std::string> &acceptedOrder, const RegisteredGroupReview &accepted,
                                  ReviewFailure *failure) {
    if (failure)
        *failure = {};
    RegisteredGroupReview current;
    if (Error e = prepareRegisteredGroupReview(effective, observations, selected, current, failure))
        return e;
    if (current != accepted)
        return reviewFailure(failure, ReviewFailureCode::kChangedEvidence, "Registered review evidence changed");
    if (acceptedOrder != current.proposedOrder)
        return reviewFailure(failure, ReviewFailureCode::kOrderNotAccepted, "Proposed order not accepted");
    for (const auto &review : current.compatibility)
        if (Error e = acceptModCompatibilityReview(effective, review.mod, review))
            return reviewFailure(failure, ReviewFailureCode::kHardCompatibility, e.message, review.mod.id);
    for (const auto &version : current.advice.versions)
        if (version.match == ModVersionMatch::kInvalidConstraint)
            return reviewFailure(failure, ReviewFailureCode::kInvalidCompatibility,
                                 "Invalid reviewed version constraint");
    return Error::success();
}

bool InstalledGroupReview::hasWarnings() const {
    if (!group.advice.softConflicts.empty())
        return true;
    for (const auto &version : group.advice.versions)
        if (version.match == ModVersionMatch::kMismatch || version.match == ModVersionMatch::kUnknown)
            return true;
    for (const auto &review : group.compatibility)
        for (const auto &diagnostic : review.diagnostics)
            if (compatibilitySeverity(diagnostic.dimension) == CompatibilitySeverity::kWarning)
                return true;
    return false;
}

void InstalledGroupReview::acceptWarnings() {
    _acceptedWarnings = group;
    _acceptedOfficial = official;
}

bool InstalledGroupReview::warningsAccepted() const {
    return !hasWarnings() || (_acceptedWarnings == group && _acceptedOfficial == official);
}

namespace {

bool validReviewScope(const ContentReviewScope &scope) {
    return !scope.targetId.empty() && !scope.profileId.empty() && !scope.profileRevision.empty() &&
           !scope.sessionToken.empty();
}

} // namespace

Error prepareInstalledGroupReview(const OfficialReleaseGraph &graph, const OfficialInstallationEvidence &current,
                                  const OfficialConfigurationProposal &official,
                                  const EffectiveGameCompatibility &effective,
                                  const std::vector<RegisteredModObservation> &observations,
                                  const std::vector<std::string> &selected, InstalledGroupReview &out,
                                  ReviewFailure *failure) {
    if (failure)
        *failure = {};
    if (!validReviewScope(effective.scope))
        return reviewFailure(failure, ReviewFailureCode::kInvalidScope, "Missing target, profile or session identity");
    if (Error e = recheckOfficialConfiguration(graph, current, official))
        return reviewFailure(failure, ReviewFailureCode::kOfficialConfiguration, e.message);
    if (effective.release != official.configuration.release)
        return reviewFailure(failure, ReviewFailureCode::kOfficialConfiguration,
                             "Effective game differs from official proposal");
    InstalledGroupReview next;
    next.official = official;
    if (Error e = prepareRegisteredGroupReview(effective, observations, selected, next.group, failure))
        return e;
    out = std::move(next);
    return Error::success();
}

Error acceptInstalledGroupReview(const OfficialReleaseGraph &graph, const OfficialInstallationEvidence &current,
                                 const EffectiveGameCompatibility &effective,
                                 const std::vector<RegisteredModObservation> &observations,
                                 const ContentProfile &profile, const InstalledGroupReview &accepted,
                                 ReviewFailure *failure) {
    if (failure)
        *failure = {};
    if (!validReviewScope(effective.scope))
        return reviewFailure(failure, ReviewFailureCode::kInvalidScope, "Missing target, profile or session identity");
    if (Error e = validateOfficialConfigurationChoice(graph, current, accepted.official, profile))
        return reviewFailure(failure, ReviewFailureCode::kOfficialConfiguration, e.message);
    if (effective.release != accepted.official.configuration.release)
        return reviewFailure(failure, ReviewFailureCode::kOfficialConfiguration,
                             "Effective game differs from official proposal");
    if (!profile.nativeMod.empty())
        return reviewFailure(failure, ReviewFailureCode::kNativeAuthorization,
                             "Native selection requires independent authorization", profile.nativeMod);
    for (const auto &mod : accepted.group.catalog)
        if (mod.kind == ContentKind::kNativeMod)
            return reviewFailure(failure, ReviewFailureCode::kNativeAuthorization,
                                 "Native alternatives require independent authorization", mod.id);
    if (Error e = acceptRegisteredGroupReview(effective, observations, accepted.group.requestedOrder,
                                              profile.enabledMods, accepted.group, failure))
        return e;
    if (!accepted.warningsAccepted())
        return reviewFailure(failure, ReviewFailureCode::kWarningsNotAccepted, "Installed warnings not accepted");
    return Error::success();
}

Error prepareInstalledNativeCandidates(const OfficialReleaseGraph &graph, const OfficialInstallationEvidence &current,
                                       const OfficialConfigurationProposal &official,
                                       const EffectiveGameCompatibility &effective,
                                       const std::vector<RegisteredModObservation> &observations,
                                       const ContentProfile &profile, InstalledNativeCandidates &out,
                                       ReviewFailure *failure) {
    if (failure)
        *failure = {};
    if (!validReviewScope(effective.scope))
        return reviewFailure(failure, ReviewFailureCode::kInvalidScope, "Missing target, profile or session identity");
    if (Error e = validateOfficialConfigurationChoice(graph, current, official, profile))
        return reviewFailure(failure, ReviewFailureCode::kOfficialConfiguration, e.message);
    if (effective.release != official.configuration.release)
        return reviewFailure(failure, ReviewFailureCode::kOfficialConfiguration,
                             "Effective game differs from official proposal");
    std::map<std::string, const RegisteredModObservation *> byId;
    for (const auto &row : observations)
        if (!byId.emplace(row.record.id, &row).second)
            return reviewFailure(failure, ReviewFailureCode::kInvalidInventory, "Duplicate registered observation",
                                 row.record.id);
    std::vector<std::string> natives;
    for (const auto &id : profile.enabledMods) {
        const auto it = byId.find(id);
        if (it == byId.end())
            return reviewFailure(failure, ReviewFailureCode::kInvalidInventory,
                                 "Missing enabled registered observation: " + id, id);
        if (it->second->observed.kind == ContentKind::kNativeMod)
            natives.push_back(id);
    }
    if (natives.size() > 256 || (natives.size() + 1) * profile.enabledMods.size() > 100000)
        return reviewFailure(failure, ReviewFailureCode::kBudget, "Native candidate review budget exceeded");
    InstalledNativeCandidates next;
    const auto evaluate = [&](const std::string &native) {
        std::vector<std::string> selected;
        for (const auto &id : profile.enabledMods)
            if (byId.at(id)->observed.kind != ContentKind::kNativeMod || id == native)
                selected.push_back(id);
        InstalledGroupReview review;
        ReviewFailure candidateFailure;
        if (Error e = prepareInstalledGroupReview(graph, current, official, effective, observations, selected, review,
                                                  &candidateFailure)) {
            next.failures.emplace(native, e.message);
            next.failureEvidence.emplace(native, candidateFailure);
            return;
        }
        if (Error e = acceptRegisteredGroupReview(effective, observations, selected, review.group.proposedOrder,
                                                  review.group, &candidateFailure)) {
            next.failures.emplace(native, e.message);
            next.failureEvidence.emplace(native, candidateFailure);
            return;
        }
        next.reviews.emplace(native, std::move(review));
    };
    evaluate("");
    for (const auto &native : natives)
        evaluate(native);
    out = std::move(next);
    return Error::success();
}

Error resolveContent(const ContentProfile &profile, const std::vector<OfficialContent> &officialCatalog,
                     const std::vector<ModInfo> &modCatalog, std::string_view baseRelease, std::string_view engine,
                     std::string_view game, ContentLaunchPlan &out) {
    if (Error e = validateProfile(profile))
        return e;
    if (baseRelease.empty())
        return Error::fail("Missing base release");
    ContentLaunchPlan plan;
    plan._baseRelease = baseRelease;
    plan._engine = engine;
    plan._game = game;
    plan._effectiveRelease = baseRelease;
    if (Error e = resolveOfficial(profile, officialCatalog, plan._effectiveRelease, plan._officialContent))
        return e;

    std::map<std::string, const ModInfo *> byId;
    for (const auto &mod : modCatalog) {
        if (mod.requiresRegisteredAuthorization())
            return Error::fail("Mod requires registered group authorization: " + mod.id);
        if (!validContentId(mod.id) || !byId.emplace(mod.id, &mod).second)
            return Error::fail("Invalid or duplicate mod ID: " + mod.id);
    }
    for (const auto &id : profile.enabledMods) {
        const auto it = byId.find(id);
        if (it == byId.end())
            return Error::fail("Missing mod: " + id);
        const auto &mod = *it->second;
        if (mod.kind != ContentKind::kNativeMod && mod.kind != ContentKind::kCommunityOverlay &&
            mod.kind != ContentKind::kCompatibilityPatch && mod.kind != ContentKind::kEnhancement)
            return Error::fail("Invalid community content kind: " + id);
        plan._enabledMods.push_back(mod);
    }
    const auto evaluate = [&](std::string_view native, std::vector<ModInfo> &group) -> Error {
        std::vector<std::string> mounted;
        bool found = native.empty();
        for (const auto &mod : plan._enabledMods) {
            if (mod.kind == ContentKind::kNativeMod) {
                if (mod.id != native)
                    continue;
                found = true;
            }
            if ((!mod.engine.empty() && mod.engine != engine) || (!mod.game.empty() && mod.game != game))
                return Error::fail("Incompatible mod: " + mod.id);
            if (!mod.releases.empty() && std::find(mod.releases.begin(), mod.releases.end(),
                                                   fs::toLower(plan._effectiveRelease)) == mod.releases.end())
                return Error::fail("Mod incompatible with effective release: " + mod.id);
            if (!mod.editions.empty() || !mod.languages.empty() || !mod.components.empty() || !mod.capabilities.empty())
                return Error::fail("Mod requires structured compatibility authorization: " + mod.id);
            if (!mod.versions.empty() || !mod.softConflicts.empty() || !mod.optional.empty() || !mod.before.empty() ||
                !mod.after.empty())
                return Error::fail("Mod requires registered group authorization: " + mod.id);
            mounted.push_back(mod.id);
            group.push_back(mod);
        }
        if (!found)
            return Error::fail("Selection is not an enabled native mod");
        return validateMods(group, mounted, engine, game);
    };
    if (Error e = evaluate(profile.nativeMod, plan._mountedMods))
        return e;
    std::vector<ModInfo> candidate;
    if (Error e = evaluate("", candidate))
        plan._nativeFailures.emplace("", e.message);
    for (const auto &mod : plan._enabledMods) {
        if (mod.kind != ContentKind::kNativeMod)
            continue;
        candidate.clear();
        if (Error e = evaluate(mod.id, candidate))
            plan._nativeFailures.emplace(mod.id, e.message);
        else
            plan._availableNativeMods.push_back(mod);
    }
    plan._nativeMod = profile.nativeMod;
    plan._resourceChoices = profile.resourceChoices;
    out = std::move(plan);
    return Error::success();
}

Error resolveInstalledContent(const OfficialReleaseGraph &graph, const OfficialInstallationEvidence &current,
                              const EffectiveGameCompatibility &effective,
                              const std::vector<RegisteredModObservation> &observations, const ContentProfile &profile,
                              const InstalledGroupReview &accepted, ContentLaunchPlan &out, ReviewFailure *failure) {
    if (Error e = acceptInstalledGroupReview(graph, current, effective, observations, profile, accepted, failure))
        return e;
    ContentProfile reviewed = profile;
    reviewed.enabledMods = accepted.group.requestedOrder;
    ContentLaunchPlan next;
    if (Error e = resolveInstalledNativeContent(graph, current, effective, observations, reviewed, {{"", accepted}},
                                                next, failure))
        return e;
    out = std::move(next);
    return Error::success();
}

Error resolveInstalledNativeContent(const OfficialReleaseGraph &graph, const OfficialInstallationEvidence &current,
                                    const EffectiveGameCompatibility &effective,
                                    const std::vector<RegisteredModObservation> &observations,
                                    const ContentProfile &profile,
                                    const std::map<std::string, InstalledGroupReview> &accepted, ContentLaunchPlan &out,
                                    ReviewFailure *failure) {
    if (failure)
        *failure = {};
    const auto selected = accepted.find(profile.nativeMod);
    if (selected == accepted.end())
        return reviewFailure(failure, ReviewFailureCode::kNativeAuthorization,
                             "Selected native group has not been accepted", profile.nativeMod);
    InstalledNativeCandidates candidates;
    if (Error e = prepareInstalledNativeCandidates(graph, current, selected->second.official, effective, observations,
                                                   profile, candidates, failure))
        return e;
    ContentLaunchPlan next;
    next._baseRelease = current.baseRelease;
    next._engine = effective.engine;
    next._game = effective.game;
    next._effectiveRelease = effective.release.id;
    next._officialContent = selected->second.official.configuration.layers;
    next._nativeFailures = candidates.failures;
    next._nativeFailureEvidence = candidates.failureEvidence;
    for (const auto &[id, review] : accepted) {
        const auto candidate = candidates.reviews.find(id);
        if (candidate == candidates.reviews.end()) {
            const auto blocked = candidates.failureEvidence.find(id);
            if (blocked != candidates.failureEvidence.end()) {
                if (failure)
                    *failure = blocked->second;
                return Error::fail(candidates.failures.at(id));
            }
            return reviewFailure(failure, ReviewFailureCode::kChangedEvidence,
                                 "Accepted native candidate is no longer enabled: " + id, id);
        }
        if (candidate->second.group != review.group)
            return reviewFailure(failure, ReviewFailureCode::kChangedEvidence,
                                 "Accepted native candidate changed: " + id, id);
        if (Error e = recheckOfficialConfiguration(graph, current, review.official))
            return reviewFailure(failure, ReviewFailureCode::kOfficialConfiguration, e.message, id);
        if (review.official.configuration != selected->second.official.configuration)
            return reviewFailure(failure, ReviewFailureCode::kOfficialConfiguration,
                                 "Accepted native candidate official configuration changed", id);
        if (!review.warningsAccepted())
            return reviewFailure(failure, ReviewFailureCode::kWarningsNotAccepted,
                                 "Native candidate warnings not accepted", id);
        next._nativeReviews.emplace(id, review);
    }
    for (const auto &[id, review] : candidates.reviews)
        if (!accepted.count(id)) {
            next._nativeFailures.emplace(id, "Native candidate has not been accepted");
            next._nativeFailureEvidence.emplace(id, ReviewFailure{ReviewFailureCode::kNativeAuthorization, {}, id});
        }
    for (const auto &id : profile.enabledMods) {
        const auto row = std::find_if(observations.begin(), observations.end(),
                                      [&](const auto &entry) { return entry.record.id == id; });
        if (row == observations.end())
            return reviewFailure(failure, ReviewFailureCode::kInvalidInventory,
                                 "Missing enabled registered observation", id);
        auto mod = row->observed;
        mod.id = id;
        mod.requireRegisteredAuthorization();
        next._enabledMods.push_back(mod);
        if (mod.kind == ContentKind::kNativeMod && accepted.count(id))
            next._availableNativeMods.push_back(mod);
    }
    next._nativeMod = profile.nativeMod;
    next._resourceChoices = profile.resourceChoices;
    next._installedReview = selected->second;
    for (const auto &id : selected->second.group.proposedOrder) {
        const auto &catalog = selected->second.group.catalog;
        const auto mod =
            std::find_if(catalog.begin(), catalog.end(), [&](const auto &entry) { return entry.id == id; });
        if (mod == catalog.end())
            return reviewFailure(failure, ReviewFailureCode::kChangedEvidence, "Missing accepted mounted entry", id);
        next._mountedMods.push_back(*mod);
    }
    out = std::move(next);
    return Error::success();
}

bool ContentLaunchPlan::allowsNative(std::string_view id) const {
    if (!valid())
        return false;
    if (id.empty())
        return !_nativeFailures.count("");
    return std::any_of(_availableNativeMods.begin(), _availableNativeMods.end(),
                       [id](const ModInfo &mod) { return mod.id == id; });
}

Error resolveProposedContent(const ContentProfile &profile, const OfficialReleaseGraph &graph,
                             const OfficialInstallationEvidence &current, const OfficialConfigurationProposal &proposal,
                             const std::vector<ModInfo> &modCatalog, std::string_view engine, std::string_view game,
                             ContentLaunchPlan &out) {
    if (Error e = validateOfficialConfigurationChoice(graph, current, proposal, profile))
        return e;
    ContentLaunchPlan next;
    if (Error e =
            resolveContent(profile, proposal.configuration.layers, modCatalog, current.baseRelease, engine, game, next))
        return e;
    if (next.effectiveRelease() != proposal.configuration.release.id ||
        next.officialContent() != proposal.configuration.layers)
        return Error::fail("Resolved official configuration differs from proposal");
    out = std::move(next);
    return Error::success();
}

Error resolveNativeSelection(const ContentLaunchPlan &current, const ContentProfile &profile,
                             const std::vector<OfficialContent> &officialCatalog,
                             const std::vector<ModInfo> &modCatalog, std::string_view baseRelease,
                             std::string_view engine, std::string_view game, std::string_view requested,
                             ContentLaunchPlan &out) {
    if (!current.allowsNative(requested))
        return Error::fail("Native selection is not authorized by the running plan");
    if (current.installedReview())
        return Error::fail("Registered launch requires fresh installed authorization");
    ContentProfile next = profile;
    next.nativeMod = requested;
    ContentLaunchPlan plan;
    if (Error e = resolveContent(next, officialCatalog, modCatalog, baseRelease, engine, game, plan))
        return e;
    if (current.baseRelease() != plan.baseRelease() || current.engine() != plan.engine() ||
        current.game() != plan.game() || current.effectiveRelease() != plan.effectiveRelease() ||
        current.officialContent() != plan.officialContent() || current.enabledMods() != plan.enabledMods())
        return Error::fail("Content configuration changed; a full launch is required");
    out = std::move(plan);
    return Error::success();
}

Error selectNativeContent(const ContentLaunchPlan &current, std::string_view requested, ContentLaunchPlan &out,
                          ReviewFailure *failure) {
    if (failure)
        *failure = {};
    if (!current.allowsNative(requested)) {
        const auto evidence = current._nativeFailureEvidence.find(std::string(requested));
        if (failure && evidence != current._nativeFailureEvidence.end()) {
            *failure = evidence->second;
            return Error::fail("Native selection is not authorized by the running plan");
        }
        return reviewFailure(failure, ReviewFailureCode::kNativeAuthorization,
                             "Native selection is not authorized by the running plan", std::string(requested));
    }
    if (!current._nativeReviews.empty()) {
        const auto review = current._nativeReviews.find(std::string(requested));
        if (review == current._nativeReviews.end())
            return reviewFailure(failure, ReviewFailureCode::kNativeAuthorization, "Native group has not been accepted",
                                 std::string(requested));
        ContentLaunchPlan next = current;
        next._nativeMod = requested;
        next._installedReview = review->second;
        next._mountedMods.clear();
        for (const auto &id : review->second.group.proposedOrder) {
            const auto &catalog = review->second.group.catalog;
            const auto mod =
                std::find_if(catalog.begin(), catalog.end(), [&](const auto &entry) { return entry.id == id; });
            if (mod == catalog.end())
                return reviewFailure(failure, ReviewFailureCode::kChangedEvidence, "Missing frozen mounted entry", id);
            next._mountedMods.push_back(*mod);
        }
        out = std::move(next);
        return Error::success();
    }
    if (current.installedReview()) {
        if (!requested.empty())
            return reviewFailure(failure, ReviewFailureCode::kNativeAuthorization,
                                 "Registered native alternative is not authorized", std::string(requested));
        out = current;
        return Error::success();
    }
    ContentProfile profile;
    for (const auto &mod : current.enabledMods())
        profile.enabledMods.push_back(mod.id);
    for (const auto &item : current.officialContent())
        profile.officialContent.push_back(item.id);
    profile.nativeMod = requested;
    if (Error e = resolveContent(profile, current.officialContent(), current.enabledMods(), current.baseRelease(),
                                 current.engine(), current.game(), out))
        return reviewFailure(failure, ReviewFailureCode::kNativeAuthorization, e.message, std::string(requested));
    return Error::success();
}

} // namespace reluva
