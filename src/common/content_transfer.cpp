// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_transfer.h"

#include "common/config.h"
#include "common/content_identity.h"
#include "common/content_names.h"
#include "common/content_path_checks.h"
#include "common/content_provenance.h"
#include "common/subtitles.h"

#include <algorithm>
#include <charconv>
#include <map>
#include <memory>
#include <set>

namespace reluva {

namespace {

constexpr size_t kMaxPortableMods = 10000;

// Every part as Reluva would have written it, so a shared file shows nothing else.
bool validSource(const PortableModSource &source) {
    const auto text = [](const std::string &value) { return validContentProvenanceText(value, false); };
    const bool digest =
        source.sha256.empty() ||
        (source.sha256.size() == 64 && source.sha256.find_first_not_of("0123456789abcdef") == std::string::npos);
    const auto &signer = source.signer;
    const bool signed2 = signer.format.empty()
                             ? signer.id.empty() && signer.key.empty()
                             : (signer.format == "minisign" || signer.format == "SSH") && !signer.id.empty() &&
                                   !signer.key.empty() && text(signer.id) && text(signer.key);
    return digest && text(source.fileName) && signed2 && shareableContentLink(source.link) == source.link;
}

Error validatePortable(const PortableContentProfile &profile) {
    if (!validContentId(profile.engine) || !validContentId(profile.game) || profile.name.empty() ||
        profile.mods.size() > kMaxPortableMods || profile.officialContent.size() > kMaxPortableMods ||
        !validContentIds(profile.officialContent) ||
        (profile.nativeIndex && *profile.nativeIndex >= profile.mods.size()) ||
        (profile.translationIndex &&
         (*profile.translationIndex >= profile.mods.size() || profile.nativeIndex == profile.translationIndex)) ||
        profile.resourceChoices.size() > kMaxResourceChoices)
        return Error::fail("Invalid portable profile");
    for (const auto &[name, slot] : profile.resourceChoices)
        if (!validResourceChoiceName(name) || (slot && *slot >= profile.mods.size()) ||
            (slot && slot == profile.translationIndex))
            return Error::fail("Invalid portable per-resource choice: " + name);
    for (const auto &mod : profile.mods)
        if (mod.name.empty() || (!mod.packageId.empty() && !validContentId(mod.packageId)) || !validSource(mod.source))
            return Error::fail("Invalid portable mod reference");
    if (!validSubtitleChoice(profile.subtitles))
        return Error::fail("Invalid portable subtitles setting");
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
            !validSource(mod.source) || !out.emplace(mod.localId, &mod).second)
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

PortableCandidateSource compareSource(const PortableModReference &reference, const PortableModCandidate &mod) {
    PortableCandidateSource out;
    if (!reference.source.sha256.empty() && !mod.packages.empty())
        out.package = std::find(mod.packages.begin(), mod.packages.end(), reference.source.sha256) != mod.packages.end()
                          ? PortableSourceMatch::kSame
                          : PortableSourceMatch::kDifferent;
    out.otherSigner = !reference.source.signer.format.empty() && !(mod.source.signer == reference.source.signer);
    return out;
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
    next.subtitles = profile.choices.subtitles;
    for (const auto &id : profile.choices.enabledMods) {
        const auto it = byId.find(id);
        if (it == byId.end() || !compatible(next, *it->second))
            return Error::fail("Missing or incompatible export candidate: " + id);
        const auto &mod = *it->second;
        if (id == profile.choices.nativeMod)
            next.nativeIndex = next.mods.size();
        next.mods.push_back({mod.packageId, mod.version, mod.name, false, mod.source});
    }
    if (!profile.choices.nativeMod.empty() && !next.nativeIndex)
        return Error::fail("Native selection is not enabled");
    // After the enabled mods, so that their slots are their places in the order.
    if (const auto &id = profile.choices.translation; !id.empty()) {
        const auto it = byId.find(id);
        if (it == byId.end() || !compatible(next, *it->second) || !it->second->translation)
            return Error::fail("Missing or incompatible export candidate: " + id);
        const auto &mod = *it->second;
        next.translationIndex = next.mods.size();
        next.mods.push_back({mod.packageId, mod.version, mod.name, false, mod.source});
    }
    for (const auto &[name, id] : profile.choices.resourceChoices) {
        std::optional<size_t> slot;
        if (!id.empty()) {
            const auto it = std::find(profile.choices.enabledMods.begin(), profile.choices.enabledMods.end(), id);
            if (it == profile.choices.enabledMods.end())
                return Error::fail("Per-resource choice of a mod that isn't enabled: " + name);
            slot = static_cast<size_t>(it - profile.choices.enabledMods.begin());
        }
        next.resourceChoices.emplace(name, slot);
    }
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
    std::vector<std::string> named = profile.choices.enabledMods;
    if (!profile.choices.translation.empty())
        named.push_back(profile.choices.translation);
    for (const auto &id : named) {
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
        combined.push_back({id, it->packageId, it->metadata.version, name, std::string(engine), std::string(game)});
        // The profile chose it as its language, which only a translation can be.
        combined.back().translation = id == profile.choices.translation;
        lastKnown.insert(id);
    }
    PortableContentProfile next;
    if (Error e = exportContentProfile(profile, engine, game, combined, next))
        return e;
    for (size_t i = 0; i < next.mods.size(); ++i)
        next.mods[i].lastKnown = lastKnown.contains(named[i]);
    out = std::move(next);
    return Error::success();
}

Error proposePortableMatches(const PortableContentProfile &profile, const std::vector<PortableModCandidate> &catalog,
                             std::vector<PortableMatchProposal> &out) {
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
            for (const auto &candidate : catalog)
                if (compatible(profile, candidate) &&
                    (reference.name == candidate.name ||
                     compareSource(reference, candidate).package == PortableSourceMatch::kSame))
                    proposal.candidates.push_back(candidate.localId);
        } else {
            for (const auto &candidate : catalog)
                if (compatible(profile, candidate) && matches(reference, candidate))
                    proposal.candidates.push_back(candidate.localId);
            proposal.state = proposal.candidates.empty()       ? PortableMatchState::kMissing
                             : proposal.candidates.size() == 1 ? PortableMatchState::kUnique
                                                               : PortableMatchState::kAmbiguous;
        }
        for (const auto &id : proposal.candidates)
            proposal.sources.push_back(compareSource(reference, *indexed.at(id)));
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

std::vector<std::string> portableEnabledMods(const PortableContentProfile &profile,
                                             const std::vector<std::string> &selected) {
    std::vector<std::string> out;
    for (size_t i = 0; i < selected.size(); ++i)
        if (profile.translationIndex != i)
            out.push_back(selected[i]);
    return out;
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
        if (it->second->translation != (profile.translationIndex == i))
            return Error::fail(it->second->translation ? "A translation chosen as a mod: " + selected[i]
                                                       : "The profile's language isn't a translation: " + selected[i]);
    }
    StoredContentProfile next;
    next.targetId = targetId;
    if (Error e = newContentIdentity(next.profileId))
        return e;
    next.name = profile.name;
    next.choices.enabledMods = portableEnabledMods(profile, selected);
    if (profile.translationIndex)
        next.choices.translation = selected[*profile.translationIndex];
    next.choices.officialContent = profile.officialContent;
    next.choices.subtitles = profile.subtitles;
    if (profile.nativeIndex)
        next.choices.nativeMod = selected[*profile.nativeIndex];
    for (const auto &[name, slot] : profile.resourceChoices)
        next.choices.resourceChoices.emplace(name, slot ? selected[*slot] : std::string());
    out = std::move(next);
    return Error::success();
}

namespace {

// As in a stored profile: their own section, named as a required feature,
// so that a Reluva without them refuses the file.
constexpr const char *kChoicesSection = "resources";
constexpr const char *kChoicesFeature = "resource-choices";
constexpr std::string_view kReleaseChoice = "release";
// The language, the same way: a Reluva without it would enable the pack as a mod.
constexpr const char *kTranslationSection = "translation";
constexpr const char *kTranslationFeature = "translation";

Error decodePortableTranslation(const Config &file, PortableContentProfile &out) {
    if (!file.hasSection(kTranslationSection))
        return Error::success();
    const auto values = file.values(kTranslationSection);
    const auto feature = values.find("required_features");
    const auto slot = values.find("slot");
    size_t index = 0;
    if (feature == values.end() || feature->second != kTranslationFeature)
        return Error::fail("Unsupported translation");
    if (values.size() != 2 || slot == values.end() || !parseIndex(slot->second, index))
        return Error::fail("Invalid translation slot");
    out.translationIndex = index;
    return Error::success();
}

Error decodePortableChoices(const Config &file, PortableContentProfile &out) {
    if (!file.hasSection(kChoicesSection))
        return Error::success();
    auto values = file.values(kChoicesSection);
    const auto feature = values.find("required_features");
    if (feature == values.end() || feature->second != kChoicesFeature)
        return Error::fail("Unsupported per-resource choices");
    values.erase(feature);
    if (values.empty() || values.size() > kMaxResourceChoices)
        return Error::fail("Invalid per-resource choice count");
    for (size_t i = 1; i <= values.size(); ++i) {
        const auto value = values.find(std::to_string(i));
        if (value == values.end())
            return Error::fail("Per-resource choices aren't numbered from 1");
        const auto colon = value->second.find(':');
        if (colon == std::string::npos)
            return Error::fail("Invalid per-resource choice " + value->first);
        const std::string who = value->second.substr(0, colon);
        std::optional<size_t> slot;
        if (who != kReleaseChoice) {
            size_t index = 0;
            if (!parseIndex(who, index))
                return Error::fail("Invalid per-resource choice " + value->first);
            slot = index;
        }
        if (!out.resourceChoices.emplace(value->second.substr(colon + 1), slot).second)
            return Error::fail("Repeated per-resource choice " + value->first);
    }
    return Error::success();
}

Error decodePortable(const Config &file, PortableContentProfile &out, bool draft = false) {
    Config features = file;
    if (features.hasSection(kChoicesSection) && features.get(kChoicesSection, "required_features") == kChoicesFeature)
        features.unset(kChoicesSection, "required_features");
    if (features.hasSection(kTranslationSection) &&
        features.get(kTranslationSection, "required_features") == kTranslationFeature)
        features.unset(kTranslationSection, "required_features");
    if (Error e = features.checkRequiredFeatures())
        return e;
    if (file.get("portable", "schema") != "1" || !file.has("portable", "native"))
        return Error::fail("Unsupported or incomplete portable profile");
    size_t count = 0;
    size_t officialCount = 0;
    if (!parseIndex(file.get("portable", "mods"), count) || count > kMaxPortableMods ||
        !parseIndex(file.get("portable", "official"), officialCount) || officialCount > kMaxPortableMods)
        return Error::fail("Invalid portable profile counts");
    if (file.sections().size() != 1 + count + officialCount + (draft ? 1 : 0) +
                                      (file.hasSection(kChoicesSection) ? 1 : 0) +
                                      (file.hasSection(kTranslationSection) ? 1 : 0))
        return Error::fail("Unexpected portable profile sections");
    PortableContentProfile next;
    next.engine = file.get("portable", "engine");
    next.game = file.get("portable", "game");
    next.name = file.get("portable", "name");
    next.subtitles = file.get("portable", "subtitles");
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
        PortableModReference mod{file.get(section, "package"), file.get(section, "version"), file.get(section, "name"),
                                 evidence == "last-known"};
        // Where to tell and find the package (P6.9c); a Reluva without them reads the rest alike.
        mod.source.sha256 = file.get(section, "source.sha256");
        mod.source.fileName = file.get(section, "source.file");
        mod.source.signer = {file.get(section, "source.signer"), file.get(section, "source.signer_id"),
                             file.get(section, "source.signer_key")};
        mod.source.link = file.get(section, "source.link");
        next.mods.push_back(std::move(mod));
    }
    for (size_t i = 0; i < officialCount; ++i)
        next.officialContent.push_back(file.get("official:" + std::to_string(i), "id"));
    if (Error e = decodePortableChoices(file, next))
        return e;
    if (Error e = decodePortableTranslation(file, next))
        return e;
    for (const auto &section : file.sections()) {
        if ((draft && section == "draft") || section == kChoicesSection || section == kTranslationSection)
            continue;
        for (const auto &[key, value] : file.values(section))
            if (key.starts_with("meta."))
                next.metadata[section][key] = value;
    }
    if (Error e = validatePortable(next))
        return e;
    out = std::move(next);
    return Error::success();
}

void encodePortable(Config &file, const PortableContentProfile &profile) {
    file.set("portable", "schema", "1");
    file.set("portable", "engine", profile.engine);
    file.set("portable", "game", profile.game);
    file.set("portable", "name", profile.name);
    file.set("portable", "mods", std::to_string(profile.mods.size()));
    file.set("portable", "official", std::to_string(profile.officialContent.size()));
    file.set("portable", "native", profile.nativeIndex ? std::to_string(*profile.nativeIndex) : "");
    file.unset("portable", "subtitles");
    if (!profile.subtitles.empty())
        file.set("portable", "subtitles", profile.subtitles);
    for (size_t i = 0; i < profile.mods.size(); ++i) {
        const auto section = "mod:" + std::to_string(i);
        const auto &mod = profile.mods[i];
        file.set(section, "package", mod.packageId);
        file.set(section, "version", mod.version);
        file.set(section, "name", mod.name);
        file.set(section, "evidence", mod.lastKnown ? "last-known" : "observed");
        const std::pair<const char *, const std::string *> sources[] = {
            {"source.sha256", &mod.source.sha256},         {"source.file", &mod.source.fileName},
            {"source.signer", &mod.source.signer.format},  {"source.signer_id", &mod.source.signer.id},
            {"source.signer_key", &mod.source.signer.key}, {"source.link", &mod.source.link}};
        for (const auto &[key, value] : sources)
            if (!value->empty())
                file.set(section, key, *value);
    }
    for (size_t i = 0; i < profile.officialContent.size(); ++i)
        file.set("official:" + std::to_string(i), "id", profile.officialContent[i]);
    file.removeSection(kChoicesSection);
    if (!profile.resourceChoices.empty()) {
        file.set(kChoicesSection, "required_features", kChoicesFeature);
        size_t i = 0;
        for (const auto &[name, slot] : profile.resourceChoices)
            file.set(kChoicesSection, std::to_string(++i),
                     (slot ? std::to_string(*slot) : std::string(kReleaseChoice)) + ":" + name);
    }
    file.removeSection(kTranslationSection);
    if (profile.translationIndex) {
        file.set(kTranslationSection, "required_features", kTranslationFeature);
        file.set(kTranslationSection, "slot", std::to_string(*profile.translationIndex));
    }
    for (const auto &[section, values] : profile.metadata)
        for (const auto &[key, value] : values)
            file.set(section, key, value);
}

Error draftPath(const std::filesystem::path &root, std::string_view targetId, std::string_view draftId,
                std::filesystem::path &out) {
    std::filesystem::path profile;
    if (Error e = contentProfilePath(root, targetId, draftId, profile))
        return e;
    out = profile.parent_path() / ("draft-" + std::string(draftId) + ".ini");
    return Error::success();
}

Error validateDraft(const ContentImportDraft &draft) {
    if (Error e = validatePortable(draft.portable))
        return e;
    if (!validLocalContentId(draft.targetId) || !validLocalContentId(draft.draftId) ||
        draft.selected.size() != draft.portable.mods.size())
        return Error::fail("Invalid draft identities or slot count");
    if (!draft.reservedProfileId.empty() &&
        (!validLocalContentId(draft.reservedProfileId) ||
         std::find(draft.selected.begin(), draft.selected.end(), "") != draft.selected.end()))
        return Error::fail("Invalid draft finalization reservation");
    if (!draft.completedProfileRevision.empty() &&
        (draft.reservedProfileId.empty() || !validLocalContentId(draft.completedProfileRevision)))
        return Error::fail("Invalid draft completion revision");
    if (draft.disposition != ContentDraftDisposition::kOpen &&
        draft.disposition != ContentDraftDisposition::kRetained &&
        draft.disposition != ContentDraftDisposition::kAbandoned)
        return Error::fail("Invalid draft disposition");
    if (!draft.completedProfileRevision.empty() && draft.disposition != ContentDraftDisposition::kOpen)
        return Error::fail("Completed draft cannot have an unfinished disposition");
    std::set<std::string> selected;
    for (const auto &id : draft.selected)
        if (!id.empty() && (!validLocalContentId(id) || !selected.insert(id).second))
            return Error::fail("Invalid or repeated draft selection");
    return Error::success();
}

Error decodeDraft(const Config &file, std::string_view targetId, std::string_view draftId, ContentImportDraft &out) {
    const auto schema = file.get("draft", "schema");
    if ((schema != "1" && schema != "2" && schema != "3") || file.get("draft", "target") != targetId ||
        file.get("draft", "id") != draftId || (schema == "1" && file.has("draft", "completed_revision")) ||
        (schema != "1" && !file.has("draft", "completed_revision")) ||
        (schema != "3" && file.has("draft", "disposition")) || (schema == "3" && !file.has("draft", "disposition")))
        return Error::fail("Invalid draft identity");
    ContentImportDraft next;
    next.targetId = targetId;
    next.draftId = draftId;
    next.revision = file.get("draft", "revision");
    next.reservedProfileId = file.get("draft", "reserved_profile");
    next.completedProfileRevision = file.get("draft", "completed_revision");
    if (schema == "3") {
        const auto disposition = file.get("draft", "disposition");
        if (disposition == "retained")
            next.disposition = ContentDraftDisposition::kRetained;
        else if (disposition == "abandoned")
            next.disposition = ContentDraftDisposition::kAbandoned;
        else if (disposition != "open")
            return Error::fail("Invalid saved draft disposition");
    }
    if (!validLocalContentId(next.revision))
        return Error::fail("Invalid draft revision");
    if (Error e = decodePortable(file, next.portable, true))
        return e;
    for (size_t i = 0; i < next.portable.mods.size(); ++i) {
        const auto key = "slot." + std::to_string(i);
        if (!file.has("draft", key))
            return Error::fail("Missing draft slot");
        next.selected.push_back(file.get("draft", key));
    }
    if (Error e = validateDraft(next))
        return e;
    out = std::move(next);
    return Error::success();
}

} // namespace

Error readPortableContentProfile(const std::filesystem::path &path, PortableContentProfile &out) {
    Config file;
    if (Error e = file.loadStrict(path, false, kPortableIniLimit, IniValueEncoding::kManaged))
        return e;
    return decodePortable(file, out);
}

Error writePortableContentProfile(const std::filesystem::path &path, const PortableContentProfile &profile) {
    if (Error e = validatePortable(profile))
        return e;
    Config file;
    if (Error e = file.loadStrict(path, true, kPortableIniLimit, IniValueEncoding::kManaged))
        return e;
    if (file.loadedFile())
        return Error::fail("Portable profile destination already exists");
    encodePortable(file, profile);
    return file.saveRecoverable();
}

Error readContentImportDraft(const std::filesystem::path &root, std::string_view targetId, std::string_view draftId,
                             ContentImportDraft &out) {
    std::filesystem::path path;
    if (Error e = draftPath(root, targetId, draftId, path))
        return e;
    if (Error e = Config::checkNoPendingTransaction(path))
        return e;
    Config file;
    if (Error e = file.loadStrict(path, false, kPortableIniLimit, IniValueEncoding::kManaged))
        return e;
    if (Error e = file.checkRecoverableSnapshot())
        return e;
    return decodeDraft(file, targetId, draftId, out);
}

namespace {

enum class DraftWrite { kEdit, kReserve, kComplete, kDisposition };

ConfigSaveResult saveImportDraftDetailed(const std::filesystem::path &root, ContentImportDraft &draft, DraftWrite write,
                                         const ConfigSaveFault &fault = {}) {
    const auto failed = [](Error e) { return ConfigSaveResult{ConfigSaveState::kFailed, std::move(e)}; };
    if (Error e = validateDraft(draft))
        return failed(std::move(e));
    std::filesystem::path path;
    if (Error e = draftPath(root, draft.targetId, draft.draftId, path))
        return failed(std::move(e));
    if (Error pending = Config::checkNoPendingTransaction(path))
        return {ConfigSaveState::kRecoveryRequired, std::move(pending)};
    Config file;
    if (Error e = file.loadStrict(path, true, kPortableIniLimit, IniValueEncoding::kManaged)) {
        if (Error pending = Config::checkNoPendingTransaction(path))
            return {ConfigSaveState::kRecoveryRequired, std::move(pending)};
        return failed(std::move(e));
    }
    if (file.loadedFile()) {
        ContentImportDraft current;
        if (Error e = decodeDraft(file, draft.targetId, draft.draftId, current))
            return failed(std::move(e));
        if (current.revision != draft.revision || current.portable != draft.portable)
            return failed(Error::fail("Draft revision or original portable choices changed"));
        if (write == DraftWrite::kDisposition) {
            auto unchanged = draft;
            unchanged.disposition = current.disposition;
            if (unchanged != current || draft.disposition == current.disposition)
                return failed(Error::fail("Disposition change must preserve draft evidence"));
        } else if (current.disposition != ContentDraftDisposition::kOpen || draft.disposition != current.disposition) {
            return failed(Error::fail("Draft requires explicit reopening"));
        }
        if (!current.reservedProfileId.empty() &&
            (current.reservedProfileId != draft.reservedProfileId || current.selected != draft.selected))
            return failed(Error::fail("Finalizing draft choices are immutable"));
        if (current.reservedProfileId != draft.reservedProfileId &&
            (write != DraftWrite::kReserve || !current.reservedProfileId.empty() || draft.reservedProfileId.empty()))
            return failed(Error::fail("Draft reservation requires explicit finalization"));
        if (current.completedProfileRevision != draft.completedProfileRevision &&
            (write != DraftWrite::kComplete || !current.completedProfileRevision.empty() ||
             draft.completedProfileRevision.empty() || current.reservedProfileId.empty()))
            return failed(Error::fail("Draft completion requires explicit finalization"));
    } else if (!draft.revision.empty()) {
        return failed(Error::fail("Previously loaded draft is missing"));
    }
    if (!file.loadedFile() && (!draft.reservedProfileId.empty() ||
                               draft.disposition != ContentDraftDisposition::kOpen || write != DraftWrite::kEdit))
        return failed(Error::fail("New draft cannot claim finalization or recovery state"));
    encodePortable(file, draft.portable);
    file.set("draft", "schema", "3");
    file.set("draft", "disposition",
             draft.disposition == ContentDraftDisposition::kRetained    ? "retained"
             : draft.disposition == ContentDraftDisposition::kAbandoned ? "abandoned"
                                                                        : "open");
    file.set("draft", "completed_revision", draft.completedProfileRevision);
    file.set("draft", "target", draft.targetId);
    file.set("draft", "id", draft.draftId);
    file.set("draft", "reserved_profile", draft.reservedProfileId);
    for (size_t i = 0; i < draft.selected.size(); ++i)
        file.set("draft", "slot." + std::to_string(i), draft.selected[i]);
    auto result = file.saveRecoverableDetailed(
        fault,
        [&](const Config &generation) {
            ContentImportDraft ignored;
            return decodeDraft(generation, draft.targetId, draft.draftId, ignored);
        },
        "draft");
    if (result.state == ConfigSaveState::kCommitted)
        draft.revision = file.generation();
    return result;
}

} // namespace

Error writeContentImportDraft(const std::filesystem::path &root, ContentImportDraft &draft) {
    return writeContentImportDraftDetailed(root, draft).error;
}

ConfigSaveResult writeContentImportDraftDetailed(const std::filesystem::path &root, ContentImportDraft &draft,
                                                 const ConfigSaveFault &fault) {
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, draft.targetId, lifecycle))
        return {ConfigSaveState::kFailed, std::move(e)};
    return saveImportDraftDetailed(root, draft, DraftWrite::kEdit, fault);
}

namespace {

Error checkImportTarget(const Config &config, const std::string &target, const ContentImportDraft &draft,
                        const std::filesystem::path &root) {
    if (Error e = config.checkRecoverableSnapshot())
        return e;
    if (config.get(target, "content.target_id") != draft.targetId || !validLocalContentId(draft.targetId))
        return Error::fail("Draft does not belong to the target");
    const auto engine = config.get(target, "engine");
    const auto game = config.get(target, "gameid");
    if ((!engine.empty() && engine != draft.portable.engine) || (!game.empty() && game != draft.portable.game))
        return Error::fail("Draft engine or game differs from target authority");
    std::vector<ContentProfileInventoryEntry> inventory;
    if (Error e = inspectContentProfileInventory(config, target, root, inventory))
        return e;
    if (!draft.reservedProfileId.empty()) {
        if (config.has(target, "content.retired." + draft.reservedProfileId) && draft.completedProfileRevision.empty())
            return Error::fail("Unfinished draft conflicts with retired profile identity");
        for (const auto &[key, value] : config.values(target))
            if (key.starts_with("content.migration.") && key.ends_with(".id") && value == draft.reservedProfileId)
                return Error::fail("Draft reservation conflicts with embedded migration");
        if (draft.completedProfileRevision.empty() &&
            config.get(target, "content.active_profile") == draft.reservedProfileId)
            return Error::fail("Unfinished draft reservation is already selected");
    }
    return Error::success();
}

Error materializeImportDraft(const std::filesystem::path &root, const ContentImportDraft &draft,
                             std::string_view engine, std::string_view game,
                             const std::vector<PortableModCandidate> &catalog, StoredContentProfile &out,
                             const ConfigSaveFault &reservationFault, const ConfigSaveFault &profileFault,
                             const ConfigSaveFault &completionFault, const Config *config, const std::string &target) {
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, draft.targetId, lifecycle))
        return e;
    ContentImportDraft current;
    if (Error e = readContentImportDraft(root, draft.targetId, draft.draftId, current))
        return e;
    if (current.revision != draft.revision || current.portable != draft.portable ||
        current.selected != draft.selected || current.reservedProfileId != draft.reservedProfileId ||
        current.completedProfileRevision != draft.completedProfileRevision || current.disposition != draft.disposition)
        return Error::fail("Draft changed since inspection");
    if (current.disposition != ContentDraftDisposition::kOpen)
        return Error::fail("Draft requires explicit reopening");
    if (engine != current.portable.engine || game != current.portable.game)
        return Error::fail("Draft belongs to a different engine or game");
    if (config)
        if (Error e = checkImportTarget(*config, target, current, root))
            return e;
    if (!current.completedProfileRevision.empty()) {
        if (Error e = checkDraftProfileUse(root, current.targetId, current.reservedProfileId))
            return e;
        return readStoredContentProfile(root, current.targetId, current.reservedProfileId, out);
    }
    StoredContentProfile candidate;
    if (Error e = importContentProfile(current.portable, engine, game, current.targetId, catalog, current.selected,
                                       candidate))
        return e;
    if (current.reservedProfileId.empty()) {
        std::set<std::string> ids;
        if (Error e = collectOccupiedProfileIds(root, current.targetId, config, ids))
            return e;
        if (Error e = allocateContentIdentity(current.reservedProfileId, [&](std::string_view id, bool &occupied) {
                occupied = ids.contains(std::string(id));
                return Error::success();
            }))
            return e;
        if (Error e = lifecycle.check())
            return e;
        auto reservation = saveImportDraftDetailed(root, current, DraftWrite::kReserve, reservationFault);
        if (reservation.state != ConfigSaveState::kCommitted)
            return reservation.error;
    }
    std::set<std::string> otherReservations;
    if (Error e = collectDraftProfileReservations(root, current.targetId, otherReservations, current.draftId))
        return e;
    if (otherReservations.contains(current.reservedProfileId))
        return Error::fail("Ambiguous import profile reservation");
    if (config)
        if (Error e = checkImportTarget(*config, target, current, root))
            return e;
    candidate.profileId = current.reservedProfileId;
    std::filesystem::path path;
    if (Error e = contentProfilePath(root, current.targetId, candidate.profileId, path))
        return e;
    if (Error e = Config::checkNoPendingTransaction(path))
        return e;
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(path, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        return Error::fail("Cannot inspect reserved import profile");
    if (!ec && std::filesystem::exists(status)) {
        StoredContentProfile existing;
        if (Error e = readStoredContentProfile(root, current.targetId, candidate.profileId, existing))
            return e;
        if (existing.name != candidate.name || existing.choices != candidate.choices)
            return Error::fail("Reserved import profile differs from draft choices");
        candidate = std::move(existing);
    } else {
        if (Error e = lifecycle.check())
            return e;
        auto publication = writeStoredContentProfileDetailed(root, candidate, profileFault);
        if (publication.state != ConfigSaveState::kCommitted)
            return publication.error;
    }
    StoredContentProfile verified;
    if (Error e = readStoredContentProfile(root, candidate.targetId, candidate.profileId, verified))
        return e;
    if (verified.revision != candidate.revision || verified.name != candidate.name ||
        verified.choices != candidate.choices)
        return Error::fail("Import profile changed before completion");
    if (config)
        if (Error e = checkImportTarget(*config, target, current, root))
            return e;
    if (Error e = lifecycle.check())
        return e;
    current.completedProfileRevision = verified.revision;
    const auto completion = saveImportDraftDetailed(root, current, DraftWrite::kComplete, completionFault);
    if (completion.state != ConfigSaveState::kCommitted)
        return completion.error;
    out = std::move(verified);
    return Error::success();
}

} // namespace

Error materializeContentImportDraft(const std::filesystem::path &root, const ContentImportDraft &draft,
                                    std::string_view engine, std::string_view game,
                                    const std::vector<PortableModCandidate> &catalog, StoredContentProfile &out,
                                    const ConfigSaveFault &reservationFault, const ConfigSaveFault &profileFault,
                                    const ConfigSaveFault &completionFault) {
    return materializeImportDraft(root, draft, engine, game, catalog, out, reservationFault, profileFault,
                                  completionFault, nullptr, {});
}

Error materializeTargetContentImportDraft(const Config &config, const std::string &target,
                                          const std::filesystem::path &root, const ContentImportDraft &draft,
                                          std::string_view engine, std::string_view game,
                                          const std::vector<PortableModCandidate> &catalog, StoredContentProfile &out,
                                          const ConfigSaveFault &reservationFault, const ConfigSaveFault &profileFault,
                                          const ConfigSaveFault &completionFault) {
    return materializeImportDraft(root, draft, engine, game, catalog, out, reservationFault, profileFault,
                                  completionFault, &config, target);
}

namespace {

ConfigSaveResult updateImportProfile(const std::filesystem::path &root, const ContentImportDraft &draft,
                                     std::string_view engine, std::string_view game,
                                     const std::vector<PortableModCandidate> &catalog,
                                     const StoredContentProfile &expected, StoredContentProfile &out,
                                     const Config *config, const std::string &target, const ConfigSaveFault &fault) {
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, draft.targetId, lifecycle))
        return {ConfigSaveState::kFailed, std::move(e)};
    const auto failed = [](Error e) { return ConfigSaveResult{ConfigSaveState::kFailed, std::move(e)}; };
    if (expected.targetId != draft.targetId || expected.revision.empty())
        return failed(Error::fail("Existing target-owned profile revision required"));
    if (Error e = checkDraftProfileUse(root, expected.targetId, expected.profileId))
        return failed(std::move(e));
    ContentImportDraft current;
    if (Error e = readContentImportDraft(root, draft.targetId, draft.draftId, current))
        return failed(std::move(e));
    if (current.revision != draft.revision || current.portable != draft.portable ||
        current.selected != draft.selected || current.reservedProfileId != draft.reservedProfileId ||
        current.completedProfileRevision != draft.completedProfileRevision || current.disposition != draft.disposition)
        return failed(Error::fail("Draft changed since inspection"));
    if (current.disposition != ContentDraftDisposition::kOpen)
        return failed(Error::fail("Draft requires explicit reopening"));
    StoredContentProfile candidate;
    if (Error e = importContentProfile(current.portable, engine, game, current.targetId, catalog, current.selected,
                                       candidate))
        return failed(std::move(e));
    StoredContentProfile existing;
    if (Error e = readStoredContentProfile(root, expected.targetId, expected.profileId, existing))
        return failed(std::move(e));
    if (existing.revision != expected.revision)
        return failed(Error::fail("Destination profile changed since inspection"));
    if (config) {
        if (Error e = checkImportTarget(*config, target, current, root))
            return failed(std::move(e));
        std::vector<ContentProfileInventoryEntry> inventory;
        if (Error e = inspectContentProfileInventory(*config, target, root, inventory))
            return failed(std::move(e));
        const auto entry = std::find_if(inventory.begin(), inventory.end(),
                                        [&](const auto &item) { return item.profile.profileId == existing.profileId; });
        if (entry == inventory.end() || !entry->primaryUsable ||
            (entry->state != ContentProfileLifecycle::kInactive &&
             entry->state != ContentProfileLifecycle::kSelected) ||
            entry->profile.revision != existing.revision)
            return failed(Error::fail("Destination profile requires lifecycle recovery"));
        if (Error e = config->checkRecoverableSnapshot())
            return failed(std::move(e));
    }
    if (Error e = lifecycle.check())
        return failed(std::move(e));
    existing.choices = std::move(candidate.choices);
    auto result = writeStoredContentProfileDetailed(root, existing, fault);
    if (result.state == ConfigSaveState::kCommitted)
        out = std::move(existing);
    return result;
}

} // namespace

Error updateProfileFromImportDraft(const std::filesystem::path &root, const ContentImportDraft &draft,
                                   std::string_view engine, std::string_view game,
                                   const std::vector<PortableModCandidate> &catalog,
                                   const StoredContentProfile &expected, StoredContentProfile &out) {
    return updateImportProfile(root, draft, engine, game, catalog, expected, out, nullptr, {}, {}).error;
}

ConfigSaveResult updateTargetProfileFromImportDraft(const Config &config, const std::string &target,
                                                    const std::filesystem::path &root, const ContentImportDraft &draft,
                                                    std::string_view engine, std::string_view game,
                                                    const std::vector<PortableModCandidate> &catalog,
                                                    const StoredContentProfile &expected, StoredContentProfile &out,
                                                    const ConfigSaveFault &fault) {
    return updateImportProfile(root, draft, engine, game, catalog, expected, out, &config, target, fault);
}

namespace {

// Preserve all profile artifacts, including quarantine directories. Lock-only
// evidence also prevents abandonment; do not infer that a lock is stale.
Error checkEmptyDraftReservation(const std::filesystem::path &root, const ContentImportDraft &draft) {
    if (draft.reservedProfileId.empty())
        return Error::success();
    std::filesystem::path path;
    if (Error e = contentProfilePath(root, draft.targetId, draft.reservedProfileId, path))
        return e;
    const auto prefix = path.filename().u8string();
    std::error_code ec;
    std::filesystem::directory_iterator it(path.parent_path(), ec);
    std::filesystem::directory_iterator end;
    size_t scanned = 0;
    for (; !ec && it != end; it.increment(ec)) {
        if (++scanned > 65536)
            return Error::fail("Draft reservation inspection limit exceeded");
        const auto name = it->path().filename().u8string();
        if (name == prefix || name.starts_with(prefix + u8"."))
            return Error::fail("Reserved profile has artifacts; retain draft instead");
        // Unbound staging evidence might belong to this reservation.
        if (name.starts_with(u8".reluva-config-"))
            return Error::fail("Unresolved staging evidence; retain draft instead");
    }
    if (ec)
        return Error::fail("Cannot inspect reserved draft profile directory");
    return Error::success();
}

ConfigSaveResult changeDraftDisposition(const std::filesystem::path &root, const ContentImportDraft &expected,
                                        ContentDraftDisposition disposition, ContentImportDraft &out,
                                        const ConfigSaveFault &fault) {
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, expected.targetId, lifecycle))
        return {ConfigSaveState::kFailed, std::move(e)};
    const auto failed = [](Error e) { return ConfigSaveResult{ConfigSaveState::kFailed, std::move(e)}; };
    ContentImportDraft current;
    if (Error e = readContentImportDraft(root, expected.targetId, expected.draftId, current)) {
        std::filesystem::path path;
        if (!draftPath(root, expected.targetId, expected.draftId, path))
            if (Error pending = Config::checkNoPendingTransaction(path))
                return {ConfigSaveState::kRecoveryRequired, std::move(pending)};
        return failed(std::move(e));
    }
    if (current != expected || !current.completedProfileRevision.empty())
        return failed(Error::fail("Current unfinished draft observation required"));
    if (disposition == current.disposition ||
        (disposition == ContentDraftDisposition::kRetained && current.disposition != ContentDraftDisposition::kOpen) ||
        (disposition == ContentDraftDisposition::kAbandoned &&
         current.disposition == ContentDraftDisposition::kAbandoned))
        return failed(Error::fail("Invalid draft disposition transition"));
    if (disposition == ContentDraftDisposition::kAbandoned ||
        current.disposition == ContentDraftDisposition::kAbandoned)
        if (Error e = checkEmptyDraftReservation(root, current))
            return failed(std::move(e));
    if (Error e = lifecycle.check())
        return failed(std::move(e));
    current.disposition = disposition;
    auto result = saveImportDraftDetailed(root, current, DraftWrite::kDisposition, fault);
    if (result.state == ConfigSaveState::kCommitted)
        out = std::move(current);
    return result;
}

} // namespace

ConfigSaveResult retainContentImportDraft(const std::filesystem::path &root, const ContentImportDraft &expected,
                                          ContentImportDraft &out, const ConfigSaveFault &fault) {
    return changeDraftDisposition(root, expected, ContentDraftDisposition::kRetained, out, fault);
}

ConfigSaveResult reopenContentImportDraft(const std::filesystem::path &root, const ContentImportDraft &expected,
                                          ContentImportDraft &out, const ConfigSaveFault &fault) {
    return changeDraftDisposition(root, expected, ContentDraftDisposition::kOpen, out, fault);
}

ConfigSaveResult abandonEmptyContentImportDraft(const std::filesystem::path &root, const ContentImportDraft &expected,
                                                ContentImportDraft &out, const ConfigSaveFault &fault) {
    return changeDraftDisposition(root, expected, ContentDraftDisposition::kAbandoned, out, fault);
}

Error deleteContentImportDraft(const std::filesystem::path &root, const ContentImportDraft &expected) {
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, expected.targetId, lifecycle))
        return e;
    std::filesystem::path path;
    if (Error e = draftPath(root, expected.targetId, expected.draftId, path))
        return e;
    if (Error e = Config::checkNoPendingTransaction(path))
        return e;
    ContentImportDraft current;
    if (Error e = readContentImportDraft(root, expected.targetId, expected.draftId, current))
        return e;
    if (current != expected)
        return Error::fail("Current draft observation required");
    const bool completed = !current.completedProfileRevision.empty();
    if (!completed && current.disposition != ContentDraftDisposition::kAbandoned)
        return Error::fail("Only a finished or discarded draft can be deleted");
    if (!completed)
        if (Error e = checkEmptyDraftReservation(root, current))
            return e;
    if (Error e = lifecycle.check())
        return e;
    // The previous generation goes first: if only it is removed, the draft
    // is still whole and deleting it again finishes the job.
    std::error_code ec;
    auto previous = path;
    previous += ".previous";
    std::filesystem::remove(previous, ec);
    if (ec)
        return Error::fail("Cannot delete the draft's previous version: " + ec.message());
    std::filesystem::remove(path, ec);
    if (ec)
        return Error::fail("Cannot delete the draft: " + ec.message());
    return Error::success();
}

ConfigReconcileResult reconcileContentImportDraft(const std::filesystem::path &root, std::string_view targetId,
                                                  std::string_view draftId) {
    std::filesystem::path path;
    if (Error e = draftPath(root, targetId, draftId, path))
        return {ConfigReconcileState::kBlocked, std::move(e)};
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(root, targetId, lifecycle))
        return {ConfigReconcileState::kBlocked, std::move(e)};
    return Config::reconcileSaveTransactionDetailed(path, kPortableIniLimit, IniValueEncoding::kManaged,
                                                    [&](const Config &file) {
                                                        ContentImportDraft ignored;
                                                        return decodeDraft(file, targetId, draftId, ignored);
                                                    });
}

Error inspectContentTargetInventory(const Config &config, const std::string &target, const std::filesystem::path &root,
                                    ContentTargetInventory &out) {
    ContentTargetInventory next;
    if (Error e = inspectContentProfileInventory(config, target, root, next.profiles))
        return e;
    const auto targetId = config.get(target, "content.target_id");
    std::filesystem::path sample;
    if (Error e = draftPath(root, targetId, std::string(32, '0'), sample))
        return e;
    const auto directory = sample.parent_path();
    std::error_code ec;
    const bool exists = std::filesystem::exists(directory, ec);
    if (ec)
        return Error::fail("Cannot inspect target draft directory");
    std::set<std::string> ids;
    if (exists) {
        const auto status = std::filesystem::symlink_status(directory, ec);
        if (ec || !std::filesystem::is_directory(status) || !plainContentEntry(directory, status))
            return Error::fail("Unsafe target draft directory");
        std::filesystem::directory_iterator it(directory, ec);
        std::filesystem::directory_iterator end;
        size_t scanned = 0;
        for (; !ec && it != end; it.increment(ec)) {
            if (++scanned > 65536)
                return Error::fail("Draft inventory entry limit exceeded");
            const auto raw = it->path().filename().u8string();
            const std::string name(raw.begin(), raw.end());
            if (!name.starts_with("draft-"))
                continue;
            const auto id = name.substr(6, 32);
            if (!validLocalContentId(id))
                return Error::fail("Invalid draft inventory filename");
            const auto base = "draft-" + id + ".ini";
            if (name == base + ".lock")
                continue;
            if (name != base && name != base + ".previous" && name != base + ".transaction" &&
                !name.starts_with(base + ".quarantine-"))
                return Error::fail("Unexpected draft inventory filename");
            ids.insert(id);
        }
        if (ec)
            return Error::fail("Cannot enumerate target drafts");
    }
    if (ids.size() > 10000)
        return Error::fail("Draft inventory identity limit exceeded");
    std::map<std::string, size_t> profiles;
    for (size_t i = 0; i < next.profiles.size(); ++i)
        profiles.emplace(next.profiles[i].profile.profileId, i);
    std::map<std::string, size_t> reservations;
    for (const auto &id : ids) {
        ContentDraftInventoryEntry entry;
        entry.draft.targetId = targetId;
        entry.draft.draftId = id;
        if (Error e = readContentImportDraft(root, targetId, id, entry.draft)) {
            entry.diagnostic = e.message;
            next.drafts.push_back(std::move(entry));
            continue;
        }
        entry.primaryUsable = true;
        const auto &draft = entry.draft;
        if (draft.reservedProfileId.empty()) {
            entry.state = std::find(draft.selected.begin(), draft.selected.end(), "") == draft.selected.end()
                              ? ContentDraftLifecycle::kReady
                              : ContentDraftLifecycle::kUnresolved;
        } else {
            if (!reservations.emplace(draft.reservedProfileId, next.drafts.size()).second)
                return Error::fail("Ambiguous draft profile reservation");
            const auto found = profiles.find(draft.reservedProfileId);
            if (found == profiles.end()) {
                if (draft.completedProfileRevision.empty())
                    entry.state = ContentDraftLifecycle::kReserved;
                else
                    entry.diagnostic = "Completed draft profile is missing";
            } else {
                const auto &profile = next.profiles[found->second];
                const bool ordinary = profile.state == ContentProfileLifecycle::kInactive ||
                                      profile.state == ContentProfileLifecycle::kSelected;
                const bool retiredComplete =
                    profile.state == ContentProfileLifecycle::kRetired && !draft.completedProfileRevision.empty();
                if (!profile.primaryUsable || !profile.legacyId.empty() || (!ordinary && !retiredComplete)) {
                    entry.diagnostic = "Reserved draft profile requires lifecycle recovery";
                } else if (!draft.completedProfileRevision.empty()) {
                    entry.state = ContentDraftLifecycle::kCompleted;
                } else {
                    const auto &choices = profile.profile.choices;
                    const auto native =
                        draft.portable.nativeIndex ? draft.selected[*draft.portable.nativeIndex] : std::string{};
                    const auto translation = draft.portable.translationIndex
                                                 ? draft.selected[*draft.portable.translationIndex]
                                                 : std::string{};
                    const bool matches = profile.profile.name == draft.portable.name &&
                                         choices.enabledMods == portableEnabledMods(draft.portable, draft.selected) &&
                                         choices.officialContent == draft.portable.officialContent &&
                                         choices.nativeMod == native && choices.translation == translation &&
                                         choices.subtitles == draft.portable.subtitles;
                    entry.state = matches ? ContentDraftLifecycle::kMatchingProfile : ContentDraftLifecycle::kDivergent;
                    if (!matches)
                        entry.diagnostic = "Reserved profile differs from draft choices";
                }
            }
        }
        if (draft.disposition == ContentDraftDisposition::kRetained && entry.state != ContentDraftLifecycle::kBlocked)
            entry.state = ContentDraftLifecycle::kRetained;
        else if (draft.disposition == ContentDraftDisposition::kAbandoned) {
            if (Error e = checkEmptyDraftReservation(root, draft)) {
                entry.state = ContentDraftLifecycle::kBlocked;
                entry.diagnostic = e.message;
            } else if (entry.state != ContentDraftLifecycle::kBlocked) {
                entry.state = ContentDraftLifecycle::kAbandoned;
            }
        }
        next.drafts.push_back(std::move(entry));
    }
    out = std::move(next);
    return Error::success();
}

Error collectDraftProfileReservations(const std::filesystem::path &root, std::string_view targetId,
                                      std::set<std::string> &out, std::string_view exceptDraft) {
    Config locator;
    locator.set("target", "content.target_id", std::string(targetId));
    ContentTargetInventory inventory;
    if (Error e = inspectContentTargetInventory(locator, "target", root, inventory))
        return e;
    std::set<std::string> next;
    for (const auto &entry : inventory.drafts) {
        if (!entry.primaryUsable)
            return Error::fail("Unresolved draft evidence blocks identity allocation");
        if (entry.draft.draftId != exceptDraft && !entry.draft.reservedProfileId.empty())
            next.insert(entry.draft.reservedProfileId);
    }
    out = std::move(next);
    return Error::success();
}

Error checkDraftProfileUse(const std::filesystem::path &root, std::string_view targetId, std::string_view profileId) {
    if (!validLocalContentId(profileId))
        return Error::fail("Invalid profile identity for draft check");
    // The synthetic target is only an inventory locator, not selection authority.
    Config locator;
    locator.set("target", "content.target_id", std::string(targetId));
    ContentTargetInventory inventory;
    if (Error e = inspectContentTargetInventory(locator, "target", root, inventory))
        return e;
    for (const auto &entry : inventory.drafts) {
        if (!entry.primaryUsable)
            return Error::fail("Unresolved draft evidence blocks ordinary profile use");
        if (entry.draft.reservedProfileId == profileId && entry.state != ContentDraftLifecycle::kCompleted)
            return Error::fail("Profile belongs to an unfinished import draft");
    }
    return Error::success();
}

Error inspectDraftModReferences(const std::filesystem::path &root, std::string_view localId,
                                std::vector<DraftModReference> &out) {
    if (!validLocalContentId(localId) || !root.is_absolute())
        return Error::fail("Invalid draft reference inventory request");
    for (const auto &part : root.relative_path())
        if (part == "." || part == "..")
            return Error::fail("Invalid draft inventory root");
    std::vector<DraftModReference> references;
    std::error_code ec;
    auto ancestor = root.root_path();
    for (const auto &part : root.relative_path()) {
        ancestor /= part;
        const auto status = std::filesystem::symlink_status(ancestor, ec);
        if (ec || !std::filesystem::is_directory(status) || !plainContentEntry(ancestor, status))
            return Error::fail("Unsafe draft inventory root ancestor");
    }
    std::filesystem::directory_iterator targets(root, ec);
    std::filesystem::directory_iterator end;
    if (ec)
        return Error::fail("Cannot enumerate draft inventory");
    size_t scanned = 0;
    for (; targets != end; targets.increment(ec)) {
        if (++scanned > 65536)
            return Error::fail("Reference inventory scan limit exceeded");
        if (ec)
            return Error::fail("Cannot enumerate draft inventory");
        const auto raw = targets->path().filename().u8string();
        const std::string name(raw.begin(), raw.end());
        if (!name.starts_with("target-"))
            continue;
        const auto targetId = name.substr(7);
        const auto status = targets->symlink_status(ec);
        if (ec || !validLocalContentId(targetId) || !std::filesystem::is_directory(status) ||
            !plainContentEntry(targets->path(), status))
            return Error::fail("Unsafe target directory in draft inventory");
        std::set<std::string> ids;
        std::filesystem::directory_iterator files(targets->path(), ec);
        if (ec)
            return Error::fail("Cannot enumerate target drafts");
        for (; files != end; files.increment(ec)) {
            if (++scanned > 65536)
                return Error::fail("Reference inventory scan limit exceeded");
            if (ec)
                return Error::fail("Cannot enumerate target drafts");
            const auto rawFile = files->path().filename().u8string();
            const std::string filename(rawFile.begin(), rawFile.end());
            if (filename.starts_with(".reluva-config-"))
                return Error::fail("Unresolved staging evidence blocks reference inventory");
            if (!filename.starts_with("draft-"))
                continue;
            if (filename.ends_with(".ini.transaction") || filename.find(".quarantine-") != std::string::npos)
                return Error::fail("Draft recovery evidence blocks reference inventory");
            if (filename.ends_with(".ini.lock"))
                continue;
            if (!filename.ends_with(".ini") && !filename.ends_with(".ini.previous"))
                return Error::fail("Unknown managed reference artifact");
            const auto id = filename.substr(6, 32);
            if (!validLocalContentId(id) ||
                (filename != "draft-" + id + ".ini" && filename != "draft-" + id + ".ini.previous"))
                return Error::fail("Invalid draft inventory filename");
            ids.insert(id);
        }
        if (ec)
            return Error::fail("Cannot enumerate target drafts");
        for (const auto &id : ids) {
            std::filesystem::path path;
            if (Error e = draftPath(root, targetId, id, path))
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
                    return Error::fail("Cannot inspect draft generation");
                if (!std::filesystem::exists(entry))
                    continue;
                if (!plainContentFile(generation, entry))
                    return Error::fail("Unsafe draft generation");
                Config file;
                if (previous) {
                    if (Error e = file.loadBackup(path, kPortableIniLimit, IniValueEncoding::kManaged))
                        return e;
                } else if (Error e = file.loadStrict(path, false, kPortableIniLimit, IniValueEncoding::kManaged)) {
                    return e;
                }
                ContentImportDraft draft;
                if (Error e = decodeDraft(file, targetId, id, draft))
                    return e;
                if (std::find(draft.selected.begin(), draft.selected.end(), localId) != draft.selected.end())
                    references.push_back({targetId, id, previous});
            }
        }
    }
    if (ec)
        return Error::fail("Cannot enumerate draft inventory");
    out = std::move(references);
    return Error::success();
}

Error inspectProfileAndDraftReferences(const std::filesystem::path &root, std::string_view localId, bool &referenced) {
    std::vector<StoredModReference> profiles;
    if (Error e = inspectStoredModReferences(root, localId, profiles))
        return e;
    std::vector<DraftModReference> drafts;
    if (Error e = inspectDraftModReferences(root, localId, drafts))
        return e;
    referenced = !profiles.empty() || !drafts.empty();
    return Error::success();
}

Error inspectManagedModReferences(const std::filesystem::path &main, const std::filesystem::path &root,
                                  std::string_view localId, bool &referenced) {
    if (!main.is_absolute() || !validLocalContentId(localId))
        return Error::fail("Invalid main reference inventory request");
    Config current;
    if (Error e = current.loadStrict(main))
        return e;
    if (Error e = current.checkRequiredFeatures())
        return e;
    bool found = false;
    bool generation = false;
    if (Error e = inspectEmbeddedModReferences(current, localId, found))
        return e;
    // Preserve unknown references in unresolved staging and quarantine.
    std::error_code ec;
    std::filesystem::directory_iterator it(main.parent_path(), ec);
    std::filesystem::directory_iterator end;
    const auto quarantine = main.filename().u8string() + u8".quarantine-";
    size_t scanned = 0;
    for (; !ec && it != end; it.increment(ec)) {
        if (++scanned > 65536)
            return Error::fail("Main reference inventory scan limit exceeded");
        const auto name = it->path().filename().u8string();
        if (name.starts_with(quarantine) || name.starts_with(u8".reluva-config-"))
            return Error::fail("Main recovery evidence blocks reference inventory");
    }
    if (ec)
        return Error::fail("Cannot enumerate main recovery evidence");
    auto previous = main;
    previous += ".previous";
    const auto status = std::filesystem::symlink_status(previous, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        return Error::fail("Cannot inspect previous main generation");
    if (!ec && std::filesystem::exists(status)) {
        Config backup;
        if (Error e = backup.loadBackup(main))
            return e;
        if (Error e = inspectEmbeddedModReferences(backup, localId, generation))
            return e;
        found = found || generation;
    }
    if (Error e = inspectProfileAndDraftReferences(root, localId, generation))
        return e;
    if (Error e = current.checkRecoverableSnapshot())
        return e;
    referenced = found || generation;
    return Error::success();
}

ConfigSaveResult removeUnreferencedLocalMod(const std::filesystem::path &registryPath,
                                            const std::filesystem::path &main, const std::filesystem::path &root,
                                            const LocalModRecord &expected, const ConfigSaveFault &fault) {
    const auto failed = [](Error e) { return ConfigSaveResult{ConfigSaveState::kFailed, std::move(e)}; };
    // Hold every currently observed target lock across the reference scan
    // and registry publication. Callers still exclude creation of new
    // target directories and generic main/registry writers.
    if (!root.is_absolute() || root == root.root_path())
        return failed(Error::fail("Invalid managed reference root"));
    auto ancestor = root.root_path();
    for (const auto &part : root.relative_path()) {
        if (part.empty() || part == "." || part == "..")
            return failed(Error::fail("Invalid managed reference root spelling"));
        ancestor /= part;
        std::error_code ec;
        const auto status = std::filesystem::symlink_status(ancestor, ec);
        if (ec || !std::filesystem::is_directory(status) || !plainContentEntry(ancestor, status))
            return failed(Error::fail("Unsafe managed reference root"));
    }
    const auto enumerate = [&](std::set<std::string> &ids) -> Error {
        std::set<std::string> next;
        std::error_code ec;
        std::filesystem::directory_iterator it(root, ec);
        std::filesystem::directory_iterator end;
        size_t scanned = 0;
        for (; !ec && it != end; it.increment(ec)) {
            if (++scanned > 65536)
                return Error::fail("Target reference lock scan limit exceeded");
            const auto raw = it->path().filename().u8string();
            const std::string name(raw.begin(), raw.end());
            if (!name.starts_with("target-"))
                continue;
            const auto id = name.substr(7);
            const auto status = it->symlink_status(ec);
            if (ec || !validLocalContentId(id) || !std::filesystem::is_directory(status) ||
                !plainContentEntry(it->path(), status) || next.size() >= 10000)
                return Error::fail("Invalid target directory in reference lock inventory");
            next.insert(id);
        }
        if (ec)
            return Error::fail("Cannot enumerate target reference locks");
        ids = std::move(next);
        return Error::success();
    };
    std::set<std::string> targets;
    if (Error e = enumerate(targets))
        return failed(std::move(e));
    std::vector<std::unique_ptr<ConfigOperationLock>> locks;
    for (const auto &id : targets) {
        auto lock = std::make_unique<ConfigOperationLock>();
        if (Error e = acquireContentTargetLock(root, id, *lock))
            return failed(std::move(e));
        locks.push_back(std::move(lock));
    }
    LocalModRegistry registry;
    if (Error e = registry.load(registryPath))
        return failed(std::move(e));
    if (Error e = registry.removeRecord(expected, [&](std::string_view id, bool &referenced) {
            return inspectManagedModReferences(main, root, id, referenced);
        }))
        return failed(std::move(e));
    std::set<std::string> currentTargets;
    if (Error e = enumerate(currentTargets))
        return failed(std::move(e));
    if (currentTargets != targets)
        return failed(Error::fail("Target reference inventory changed during removal"));
    for (const auto &lock : locks)
        if (Error e = lock->check())
            return failed(std::move(e));
    return registry.saveDetailed(fault);
}

} // namespace reluva
