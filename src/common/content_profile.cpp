// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_profile.h"

#include "common/config.h"

#include "common/content_names.h"
#include "common/fs.h"

#include <algorithm>
#include <map>
#include <set>

namespace reluva {

namespace {

Error validateIds(const std::vector<std::string> &ids) {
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

Error resolveOfficial(const ContentProfile &profile, const std::vector<OfficialContent> &catalog,
                      std::string &release, std::vector<OfficialContent> &layers) {
    std::map<std::string, const OfficialContent *> byId;
    for (const auto &item : catalog) {
        if (!validContentId(item.id) || !officialKind(item.kind) || !byId.emplace(item.id, &item).second)
            return Error::fail("Invalid or duplicate official content: " + item.id);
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

Error resolveContent(const ContentProfile &profile, const std::vector<OfficialContent> &officialCatalog,
                     const std::vector<ModInfo> &modCatalog, std::string_view baseRelease,
                     std::string_view engine, std::string_view game, ContentLaunchPlan &out) {
    if (Error e = validateProfile(profile))
        return e;
    if (baseRelease.empty())
        return Error::fail("Missing base release");
    ContentLaunchPlan plan;
    plan._effectiveRelease = baseRelease;
    if (Error e = resolveOfficial(profile, officialCatalog, plan._effectiveRelease, plan._officialContent))
        return e;

    std::map<std::string, const ModInfo *> byId;
    for (const auto &mod : modCatalog) {
        if (!validContentId(mod.id) || !byId.emplace(mod.id, &mod).second)
            return Error::fail("Invalid or duplicate mod ID: " + mod.id);
    }
    bool nativeSelected = profile.nativeMod.empty();
    std::vector<std::string> mounted;
    for (const auto &id : profile.enabledMods) {
        const auto it = byId.find(id);
        if (it == byId.end())
            return Error::fail("Missing mod: " + id);
        const auto &mod = *it->second;
        if (mod.kind != ContentKind::kNativeMod && mod.kind != ContentKind::kCommunityOverlay &&
            mod.kind != ContentKind::kCompatibilityPatch && mod.kind != ContentKind::kEnhancement)
            return Error::fail("Invalid community content kind: " + id);
        if ((!mod.engine.empty() && mod.engine != engine) || (!mod.game.empty() && mod.game != game))
            return Error::fail("Incompatible mod: " + id);
        if (!mod.releases.empty() &&
            std::find(mod.releases.begin(), mod.releases.end(), fs::toLower(plan._effectiveRelease)) == mod.releases.end())
            return Error::fail("Mod incompatible with effective release: " + id);
        if (mod.kind == ContentKind::kNativeMod) {
            plan._availableNativeMods.push_back(mod);
            if (id != profile.nativeMod)
                continue;
            nativeSelected = true;
        }
        mounted.push_back(id);
        plan._mountedMods.push_back(mod);
    }
    if (!nativeSelected)
        return Error::fail("Selection is not an enabled native mod");
    // Dependencies and conflicts apply to mounted content, not alternative
    // native campaigns that are merely available for selection.
    if (Error e = validateMods(modCatalog, mounted, engine, game))
        return e;
    plan._nativeMod = profile.nativeMod;
    out = std::move(plan);
    return Error::success();
}

bool ContentLaunchPlan::allowsNative(std::string_view id) const {
    if (!valid())
        return false;
    if (id.empty())
        return true;
    return std::any_of(_availableNativeMods.begin(), _availableNativeMods.end(),
                       [id](const ModInfo &mod) { return mod.id == id; });
}

Error resolveNativeSelection(const ContentLaunchPlan &current, const ContentProfile &profile,
                             const std::vector<OfficialContent> &officialCatalog,
                             const std::vector<ModInfo> &modCatalog, std::string_view baseRelease,
                             std::string_view engine, std::string_view game, std::string_view requested,
                             ContentLaunchPlan &out) {
    if (!current.allowsNative(requested))
        return Error::fail("Native selection is not authorized by the running plan");
    ContentProfile next = profile;
    next.nativeMod = requested;
    ContentLaunchPlan plan;
    if (Error e = resolveContent(next, officialCatalog, modCatalog, baseRelease, engine, game, plan))
        return e;
    if (current.effectiveRelease() != plan.effectiveRelease() ||
        current.officialContent().size() != plan.officialContent().size() ||
        current.availableNativeMods().size() != plan.availableNativeMods().size())
        return Error::fail("Content configuration changed; a full launch is required");
    for (size_t i = 0; i < current.officialContent().size(); ++i)
        if (current.officialContent()[i].id != plan.officialContent()[i].id)
            return Error::fail("Official content changed; a full launch is required");
    for (size_t i = 0; i < current.availableNativeMods().size(); ++i)
        if (current.availableNativeMods()[i].id != plan.availableNativeMods()[i].id)
            return Error::fail("Native availability changed; a full launch is required");
    std::vector<std::string> oldOverlays;
    std::vector<std::string> newOverlays;
    for (const auto &mod : current.mountedMods())
        if (mod.kind != ContentKind::kNativeMod)
            oldOverlays.push_back(mod.id);
    for (const auto &mod : plan.mountedMods())
        if (mod.kind != ContentKind::kNativeMod)
            newOverlays.push_back(mod.id);
    if (oldOverlays != newOverlays)
        return Error::fail("Community overlays changed; a full launch is required");
    out = std::move(plan);
    return Error::success();
}

} // namespace reluva
