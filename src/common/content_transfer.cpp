// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_transfer.h"

#include "common/config.h"
#include "common/content_identity.h"
#include "common/content_names.h"

#include <algorithm>
#include <charconv>
#include <map>
#include <set>

namespace reluva {

namespace {

constexpr size_t kMaxPortableMods = 10000;

Error validatePortable(const PortableContentProfile &profile) {
    if (!validContentId(profile.engine) || !validContentId(profile.game) || profile.name.empty() ||
        profile.mods.size() > kMaxPortableMods || profile.officialContent.size() > kMaxPortableMods ||
        !validContentIds(profile.officialContent) ||
        (profile.nativeIndex && *profile.nativeIndex >= profile.mods.size()))
        return Error::fail("Invalid portable profile");
    for (const auto &mod : profile.mods)
        if (mod.name.empty() || (!mod.packageId.empty() && !validContentId(mod.packageId)))
            return Error::fail("Invalid portable mod reference");
    std::set<std::string> knownSections{"portable"};
    for (size_t i = 0; i < profile.mods.size(); ++i)
        knownSections.insert("mod:" + std::to_string(i));
    for (size_t i = 0; i < profile.officialContent.size(); ++i)
        knownSections.insert("official:" + std::to_string(i));
    for (const auto &[section, values] : profile.metadata) {
        if (!knownSections.contains(section))
            return Error::fail("Invalid portable metadata section");
        for (const auto &[key, value] : values) {
            (void)value;
            if (!key.starts_with("meta.") || key.size() == 5 || !validContentId(key))
                return Error::fail("Invalid portable metadata key");
        }
    }
    return Error::success();
}

Error indexCatalog(const std::vector<PortableModCandidate> &catalog,
                   std::map<std::string, const PortableModCandidate *> &out) {
    for (const auto &mod : catalog) {
        if (!validLocalContentId(mod.localId) || !validContentId(mod.engine) || !validContentId(mod.game) ||
            (!mod.packageId.empty() && !validContentId(mod.packageId)) || mod.name.empty() ||
            !out.emplace(mod.localId, &mod).second)
            return Error::fail("Invalid or duplicate installed-copy candidate");
    }
    return Error::success();
}

bool compatible(const PortableContentProfile &profile, const PortableModCandidate &mod) {
    return profile.engine == mod.engine && profile.game == mod.game;
}

bool matches(const PortableModReference &reference, const PortableModCandidate &mod) {
    return !reference.packageId.empty() && reference.packageId == mod.packageId &&
           (reference.version.empty() || reference.version == mod.version);
}

bool parseIndex(const std::string &value, size_t &out) {
    if (value.empty())
        return false;
    const auto result = std::from_chars(value.data(), value.data() + value.size(), out);
    return result.ec == std::errc{} && result.ptr == value.data() + value.size();
}

} // namespace

Error exportContentProfile(const StoredContentProfile &profile, std::string_view engine, std::string_view game,
                           const std::vector<PortableModCandidate> &catalog, PortableContentProfile &out) {
    std::map<std::string, const PortableModCandidate *> byId;
    if (Error e = indexCatalog(catalog, byId))
        return e;
    if (!validContentIds(profile.choices.enabledMods))
        return Error::fail("Invalid enabled mod list");
    PortableContentProfile next;
    next.engine = engine;
    next.game = game;
    next.name = profile.name;
    next.officialContent = profile.choices.officialContent;
    for (const auto &id : profile.choices.enabledMods) {
        const auto it = byId.find(id);
        if (it == byId.end() || !compatible(next, *it->second))
            return Error::fail("Missing or incompatible export candidate: " + id);
        const auto &mod = *it->second;
        if (id == profile.choices.nativeMod)
            next.nativeIndex = next.mods.size();
        next.mods.push_back({mod.packageId, mod.version, mod.name});
    }
    if (!profile.choices.nativeMod.empty() && !next.nativeIndex)
        return Error::fail("Native selection is not enabled");
    if (Error e = validatePortable(next))
        return e;
    out = std::move(next);
    return Error::success();
}

Error exportContentProfileWithRegistry(const StoredContentProfile &profile, std::string_view engine,
    std::string_view game, const std::vector<PortableModCandidate> &catalog,
    const LocalModRegistry &registry, PortableContentProfile &out) {
    std::map<std::string, const PortableModCandidate *> indexed;
    if (Error e = indexCatalog(catalog, indexed))
        return e;
    auto combined = catalog;
    std::set<std::string> lastKnown;
    for (const auto &id : profile.choices.enabledMods) {
        if (indexed.contains(id))
            continue;
        const auto it = std::find_if(registry.records().begin(), registry.records().end(),
            [&](const LocalModRecord &record) { return record.id == id; });
        if (it == registry.records().end() || !it->associatedWith(game))
            return Error::fail("Missing registry export evidence");
        auto name = it->metadata.displayName;
        if (name.empty())
            name = it->metadata.folderName;
        if (name.empty())
            name = it->packageId;
        if (name.empty())
            name = "Unknown mod";
        combined.push_back({id, it->packageId, it->metadata.version, name,
                            std::string(engine), std::string(game)});
        lastKnown.insert(id);
    }
    PortableContentProfile next;
    if (Error e = exportContentProfile(profile, engine, game, combined, next))
        return e;
    for (size_t i = 0; i < next.mods.size(); ++i)
        next.mods[i].lastKnown = lastKnown.contains(profile.choices.enabledMods[i]);
    out = std::move(next);
    return Error::success();
}

Error proposePortableMatches(const PortableContentProfile &profile,
    const std::vector<PortableModCandidate> &catalog, std::vector<PortableMatchProposal> &out) {
    if (Error e = validatePortable(profile))
        return e;
    std::map<std::string, const PortableModCandidate *> indexed;
    if (Error e = indexCatalog(catalog, indexed))
        return e;
    std::vector<PortableMatchProposal> proposals;
    for (const auto &reference : profile.mods) {
        PortableMatchProposal proposal;
        if (reference.packageId.empty()) {
            proposal.state = PortableMatchState::kManifestless;
        } else {
            for (const auto &candidate : catalog)
                if (compatible(profile, candidate) && matches(reference, candidate))
                    proposal.candidates.push_back(candidate.localId);
            proposal.state = proposal.candidates.empty() ? PortableMatchState::kMissing :
                proposal.candidates.size() == 1 ? PortableMatchState::kUnique : PortableMatchState::kAmbiguous;
        }
        proposals.push_back(std::move(proposal));
    }
    out = std::move(proposals);
    return Error::success();
}

Error portableModCandidates(const PortableContentProfile &profile, size_t index,
                            const std::vector<PortableModCandidate> &catalog, std::vector<std::string> &out) {
    if (Error e = validatePortable(profile))
        return e;
    if (index >= profile.mods.size())
        return Error::fail("Invalid portable mod index");
    std::map<std::string, const PortableModCandidate *> byId;
    if (Error e = indexCatalog(catalog, byId))
        return e;
    std::vector<std::string> candidates;
    for (const auto &mod : catalog)
        if (compatible(profile, mod) && matches(profile.mods[index], mod))
            candidates.push_back(mod.localId);
    out = std::move(candidates);
    return Error::success();
}

Error importContentProfile(const PortableContentProfile &profile, std::string_view engine, std::string_view game,
                           std::string_view targetId, const std::vector<PortableModCandidate> &catalog,
                           const std::vector<std::string> &selected, StoredContentProfile &out) {
    if (Error e = validatePortable(profile))
        return e;
    if (profile.engine != engine || profile.game != game || !validLocalContentId(targetId))
        return Error::fail("Portable profile does not match target game");
    if (selected.size() != profile.mods.size() || !validContentIds(selected))
        return Error::fail("Explicit distinct installed-copy selections required");
    std::map<std::string, const PortableModCandidate *> byId;
    if (Error e = indexCatalog(catalog, byId))
        return e;
    for (size_t i = 0; i < selected.size(); ++i) {
        const auto it = byId.find(selected[i]);
        if (it == byId.end() || !compatible(profile, *it->second))
            return Error::fail("Missing or incompatible installed-copy selection");
        const auto &reference = profile.mods[i];
        if (!reference.packageId.empty() && !matches(reference, *it->second))
            return Error::fail("Selected copy does not match package/version reference");
    }
    StoredContentProfile next;
    next.targetId = targetId;
    if (Error e = newContentIdentity(next.profileId))
        return e;
    next.name = profile.name;
    next.choices.enabledMods = selected;
    next.choices.officialContent = profile.officialContent;
    if (profile.nativeIndex)
        next.choices.nativeMod = selected[*profile.nativeIndex];
    out = std::move(next);
    return Error::success();
}

Error readPortableContentProfile(const std::filesystem::path &path, PortableContentProfile &out) {
    Config file;
    if (Error e = file.loadStrict(path, false, kPortableIniLimit, IniValueEncoding::kManaged))
        return e;
    if (Error e = file.checkRequiredFeatures())
        return e;
    if (file.get("portable", "schema") != "1" || !file.has("portable", "native"))
        return Error::fail("Unsupported or incomplete portable profile");
    size_t count = 0;
    size_t officialCount = 0;
    if (!parseIndex(file.get("portable", "mods"), count) || count > kMaxPortableMods ||
        !parseIndex(file.get("portable", "official"), officialCount) || officialCount > kMaxPortableMods)
        return Error::fail("Invalid portable profile counts");
    if (file.sections().size() != 1 + count + officialCount)
        return Error::fail("Unexpected portable profile sections");
    PortableContentProfile next;
    next.engine = file.get("portable", "engine");
    next.game = file.get("portable", "game");
    next.name = file.get("portable", "name");
    const auto native = file.get("portable", "native");
    if (!native.empty()) {
        size_t index = 0;
        if (!parseIndex(native, index))
            return Error::fail("Invalid native index");
        next.nativeIndex = index;
    }
    for (size_t i = 0; i < count; ++i) {
        const auto section = "mod:" + std::to_string(i);
        if (!file.has(section, "package") || !file.has(section, "version"))
            return Error::fail("Incomplete portable mod reference");
        const auto evidence = file.get(section, "evidence");
        if (file.has(section, "evidence") && evidence != "last-known" && evidence != "observed")
            return Error::fail("Invalid portable reference evidence");
        next.mods.push_back({file.get(section, "package"), file.get(section, "version"),
                             file.get(section, "name"), evidence == "last-known"});
    }
    for (size_t i = 0; i < officialCount; ++i)
        next.officialContent.push_back(file.get("official:" + std::to_string(i), "id"));
    for (const auto &section : file.sections())
        for (const auto &[key, value] : file.values(section))
            if (key.starts_with("meta."))
                next.metadata[section][key] = value;
    if (Error e = validatePortable(next))
        return e;
    out = std::move(next);
    return Error::success();
}

Error writePortableContentProfile(const std::filesystem::path &path, const PortableContentProfile &profile) {
    if (Error e = validatePortable(profile))
        return e;
    if (profile.officialContent.size() > kMaxPortableMods)
        return Error::fail("Too many official content references");
    Config file;
    if (Error e = file.loadStrict(path, true, kPortableIniLimit, IniValueEncoding::kManaged))
        return e;
    if (file.loadedFile())
        return Error::fail("Portable profile destination already exists");
    file.set("portable", "schema", "1");
    file.set("portable", "engine", profile.engine);
    file.set("portable", "game", profile.game);
    file.set("portable", "name", profile.name);
    file.set("portable", "mods", std::to_string(profile.mods.size()));
    file.set("portable", "official", std::to_string(profile.officialContent.size()));
    file.set("portable", "native", profile.nativeIndex ? std::to_string(*profile.nativeIndex) : "");
    for (size_t i = 0; i < profile.mods.size(); ++i) {
        const auto section = "mod:" + std::to_string(i);
        const auto &mod = profile.mods[i];
        file.set(section, "package", mod.packageId);
        file.set(section, "version", mod.version);
        file.set(section, "name", mod.name);
        if (mod.lastKnown)
            file.set(section, "evidence", "last-known");
    }
    for (size_t i = 0; i < profile.officialContent.size(); ++i)
        file.set("official:" + std::to_string(i), "id", profile.officialContent[i]);
    for (const auto &[section, values] : profile.metadata)
        for (const auto &[key, value] : values)
            file.set(section, key, value);
    return file.saveRecoverable();
}

} // namespace reluva
