// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_session.h"

#include "common/sha256.h"

#include <algorithm>
#include <set>

namespace reluva {

namespace {

Error refuse(ReviewFailure *failure, ReviewFailureCode code, const std::string &message, std::string_view localId) {
    if (failure)
        *failure = ReviewFailure{code, {}, std::string(localId)};
    return Error::fail(message);
}

// The profile's translation among this game's registered mods, as it is
// now; none if the profile plays the game's own language.
Error findTranslation(const ContentGame &game, const ContentProfile &choices,
                      const std::vector<RegisteredModObservation> &observations, std::optional<ContentTranslation> &out,
                      ReviewFailure *failure) {
    out.reset();
    const auto &id = choices.translation;
    if (id.empty())
        return Error::success();
    const auto row = std::find_if(observations.begin(), observations.end(),
                                  [&](const auto &entry) { return entry.record.id == id; });
    if (row == observations.end() || !row->metadataUsable || row->folderState != LocalModFolderState::kAvailable)
        return refuse(failure, ReviewFailureCode::kInvalidInventory, "The profile's translation isn't readable: " + id,
                      id);
    const auto &mod = row->observed;
    if (mod.kind != ContentKind::kTranslation || mod.engine != game.engine || mod.game != game.game)
        return refuse(failure, ReviewFailureCode::kHardCompatibility,
                      "The profile's translation isn't one for this game: " + (mod.name.empty() ? id : mod.name), id);
    if (!game.support.translations)
        return refuse(failure, ReviewFailureCode::kHardCompatibility,
                      "This game's engine can't show translations yet: " + (mod.name.empty() ? id : mod.name), id);
    out = ContentTranslation{mod, row->record.folder};
    return Error::success();
}

std::string joined(const std::vector<std::string> &values) {
    std::string text;
    for (const auto &value : values)
        text += (text.empty() ? "" : " or ") + value;
    return text;
}

const char *dimensionName(CompatibilityDimension dimension) {
    switch (dimension) {
    case CompatibilityDimension::kEngine:
        return "engine";
    case CompatibilityDimension::kGame:
        return "game";
    case CompatibilityDimension::kRelease:
        return "release";
    case CompatibilityDimension::kEdition:
        return "edition";
    case CompatibilityDimension::kLanguage:
        return "language";
    case CompatibilityDimension::kComponent:
        return "component";
    case CompatibilityDimension::kCapability:
        return "capability";
    }
    return "requirement";
}

const char *operatorText(ModVersionOperator op) {
    switch (op) {
    case ModVersionOperator::kExact:
        return "";
    case ModVersionOperator::kAtLeast:
        return "at least ";
    case ModVersionOperator::kAtMost:
        return "at most ";
    case ModVersionOperator::kGreater:
        return "newer than ";
    case ModVersionOperator::kLess:
        return "older than ";
    }
    return "";
}

} // namespace

ContentGame baseContentGame(std::string_view engine, std::string_view game, std::string_view installationToken,
                            ContentSupport support) {
    ContentGame out;
    out.engine = engine;
    out.game = game;
    out.release = kBaseContentRelease;
    out.graph.releases.push_back(OfficialRelease{out.release, {}, {}, {}});
    out.evidence.baseRelease = out.release;
    out.evidence.installationToken = installationToken;
    out.support = support;
    return out;
}

bool ContentSessionReview::hasWarnings() const {
    return std::any_of(candidates.reviews.begin(), candidates.reviews.end(),
                       [](const auto &entry) { return entry.second.hasWarnings(); });
}

std::vector<std::string> ContentSessionReview::warnings() const {
    std::map<std::string, std::string> names;
    for (const auto &[native, review] : candidates.reviews)
        for (const auto &mod : review.group.catalog)
            names.emplace(mod.id, mod.name.empty() ? mod.id : mod.name);
    const auto name = [&](const std::string &id) {
        const auto it = names.find(id);
        return it == names.end() ? id : it->second;
    };
    // A mod shared by several native alternatives warns once.
    std::set<std::string> seen;
    std::vector<std::string> out;
    const auto add = [&](std::string line) {
        if (seen.insert(line).second)
            out.push_back(std::move(line));
    };
    for (const auto &[native, review] : candidates.reviews) {
        const auto &advice = review.group.advice;
        for (const auto &conflict : advice.softConflicts)
            add(name(conflict.dependentId) + " may not work well with " + name(conflict.installedId) + ".");
        for (const auto &version : advice.versions) {
            const auto &wanted = version.requirement;
            const std::string want = name(wanted.dependentId) + " wants " + name(version.installedId) + " " +
                                     operatorText(wanted.op) + wanted.version;
            if (version.match == ModVersionMatch::kMismatch)
                add(want + "; this copy is " + version.installedVersion + ".");
            else if (version.match == ModVersionMatch::kUnknown)
                add(want + "; this copy's version can't be compared.");
        }
        for (const auto &compatibility : review.group.compatibility)
            for (const auto &diagnostic : compatibility.diagnostics)
                if (compatibilitySeverity(diagnostic.dimension) == CompatibilitySeverity::kWarning)
                    add(name(compatibility.mod.id) + " was made for " + dimensionName(diagnostic.dimension) + " " +
                        joined(diagnostic.expected) + ", not " +
                        (diagnostic.observed.empty() ? std::string("this one") : diagnostic.observed) + ".");
    }
    return out;
}

std::string contentChoiceRelease(const ContentGame &game, const ContentProfile &choices) {
    if (choices.officialContent.empty())
        return game.release;
    for (const auto &layer : game.graph.transitions)
        if (layer.id == choices.officialContent.back())
            return layer.resultRelease;
    return {};
}

Error prepareContentSession(const ContentGame &game, const StoredContentProfile &profile, std::string_view sessionToken,
                            const std::vector<RegisteredModObservation> &observations, ContentSessionReview &out,
                            ReviewFailure *failure) {
    if (failure)
        *failure = {};
    ContentSessionReview next;
    next.game = game;
    next.profile = profile;
    next.effective.engine = game.engine;
    next.effective.game = game.game;
    next.effective.capabilities = game.capabilities;
    next.effective.scope = {profile.targetId, profile.profileId, profile.revision, std::string(sessionToken)};
    const auto release = contentChoiceRelease(game, profile.choices);
    if (release.empty())
        return refuse(failure, ReviewFailureCode::kOfficialConfiguration,
                      "The profile's official content isn't installed: " + profile.choices.officialContent.back(), {});
    OfficialConfigurationProposal official;
    if (Error e = proposeOfficialConfiguration(game.graph, game.evidence, release, official))
        return refuse(failure, ReviewFailureCode::kOfficialConfiguration, e.message, {});
    next.effective.release = official.configuration.release;
    std::optional<ContentTranslation> translation;
    if (Error e = findTranslation(game, profile.choices, observations, translation, failure))
        return e;
    if (Error e = prepareInstalledNativeCandidates(game.graph, game.evidence, official, next.effective, observations,
                                                   profile.choices, next.candidates, failure))
        return e;
    const auto &native = profile.choices.nativeMod;
    const auto selected = next.candidates.reviews.find(native);
    if (selected == next.candidates.reviews.end()) {
        if (failure && next.candidates.failureEvidence.count(native))
            *failure = next.candidates.failureEvidence.at(native);
        const auto why = next.candidates.failures.find(native);
        return Error::fail(why != next.candidates.failures.end() ? why->second
                                                                 : "The selected mods can't be used together");
    }
    for (const auto &mod : selected->second.group.catalog) {
        const bool isNative = mod.kind == ContentKind::kNativeMod;
        if (isNative ? !game.support.nativeMods : !game.support.overlays)
            return refuse(failure, ReviewFailureCode::kNativeAuthorization,
                          "This game's engine can't load " + std::string(isNative ? "native mods" : "overlay mods") +
                              " yet: " + (mod.name.empty() ? mod.id : mod.name),
                          mod.id);
    }
    // Native alternatives the engine can't switch to are left out, so the
    // plan never offers them.
    if (!game.support.nativeMods)
        for (auto it = next.candidates.reviews.begin(); it != next.candidates.reviews.end();)
            it = it->first == native ? std::next(it) : next.candidates.reviews.erase(it);
    out = std::move(next);
    return Error::success();
}

std::filesystem::path ContentSession::folder(std::string_view localId) const {
    const auto it = _folders.find(std::string(localId));
    return it == _folders.end() ? std::filesystem::path() : it->second;
}

std::shared_ptr<const std::vector<uint8_t>> ContentSession::approvedCode(std::string_view container,
                                                                         std::string_view name) const {
    const auto it = _code.find({std::string(container), normalizeArchiveName(name)});
    return it == _code.end() ? nullptr : it->second;
}

std::vector<std::string> ContentSession::approvedCodeDigests() const {
    std::vector<std::string> digests;
    for (const auto &[where, bytes] : _code) {
        Sha256 hash;
        hash.update(bytes->data(), bytes->size());
        digests.push_back(hash.hexDigest());
    }
    for (const auto &patch : _patches)
        digests.push_back(patch.digest);
    for (const auto &script : _scripts)
        digests.push_back(script.digest);
    std::sort(digests.begin(), digests.end());
    return digests;
}

Error ContentSession::selectNative(std::string_view localId, ContentSession &out, ReviewFailure *failure) const {
    ContentLaunchPlan plan;
    if (Error e = selectNativeContent(_plan, localId, plan, failure))
        return e;
    ContentSession next = *this;
    next._plan = std::move(plan);
    out = std::move(next);
    return Error::success();
}

Error startContentSession(const ContentGame &game, const ContentSessionReview &review, bool acceptWarnings,
                          const std::vector<RegisteredModObservation> &observations, ContentSession &out,
                          ReviewFailure *failure) {
    if (failure)
        *failure = {};
    if (game != review.game)
        return refuse(failure, ReviewFailureCode::kChangedEvidence, "The game changed since its mods were reviewed",
                      {});
    auto accepted = review.candidates.reviews;
    if (acceptWarnings)
        for (auto &[native, group] : accepted)
            group.acceptWarnings();
    ContentLaunchPlan plan;
    if (Error e = resolveInstalledNativeContent(game.graph, game.evidence, review.effective, observations,
                                                review.profile.choices, accepted, plan, failure))
        return e;
    ContentSession next;
    if (Error e = findTranslation(game, review.profile.choices, observations, next._translation, failure))
        return e;
    next._subtitles = review.profile.choices.subtitles;
    next._game = game;
    next._scope = review.effective.scope;
    for (const auto &mod : plan.enabledMods()) {
        const auto row = std::find_if(observations.begin(), observations.end(),
                                      [&](const auto &entry) { return entry.record.id == mod.id; });
        if (row == observations.end())
            return refuse(failure, ReviewFailureCode::kInvalidInventory, "Missing enabled mod: " + mod.id, mod.id);
        next._folders.emplace(mod.id, row->record.folder);
    }
    next._plan = std::move(plan);
    out = std::move(next);
    return Error::success();
}

} // namespace reluva
