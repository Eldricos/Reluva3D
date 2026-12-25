// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_patch.h"
#include "common/content_profile.h"
#include "common/content_script.h"

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** What an engine's content adapter applies from a profile at launch. */
struct ContentSupport {
    bool overlays = false;     ///< community overlays and compatibility patches
    bool nativeMods = false;   ///< the game's own mod mechanism, one at a time
    bool translations = false; ///< a translation pack's text in place of the game's (common/translation.h)
    bool subtitles = false;    ///< spoken lines Reluva shows over the game's picture (common/subtitles.h)
    bool operator==(const ContentSupport &) const = default;
};

/**
 * How an engine describes one installed game to the shared resolver. Every
 * engine fills the same structure; only the evidence differs.
 */
struct ContentGame {
    std::string engine;
    std::string game;
    OfficialReleaseGraph graph;
    /** Observed by the adapter; the resolver compares it, never verifies it. */
    OfficialInstallationEvidence evidence;
    /**
     * The release, from graph, that the launch plays unless its profile
     * chooses official layers (contentChoiceRelease).
     */
    std::string release;
    std::vector<std::string> capabilities;
    ContentSupport support;
    bool operator==(const ContentGame &) const = default;
};

/** A profile's translation as a session finds it: its pack's metadata and folder. */
struct ContentTranslation {
    ModInfo info; ///< its translationLanguage the language
    std::filesystem::path folder;
};

/** A native mod as a session finds it: its metadata and its folder. */
struct ContentNativeMod {
    ModInfo info;
    std::filesystem::path folder;
};

/**
 * A game with one release and no official layers: what every engine has
 * until it supplies verified release data (Phase 4).
 * @param installationToken Opaque evidence that changes when the
 *        installation does; equal tokens mean the same installation.
 */
ContentGame baseContentGame(std::string_view engine, std::string_view game, std::string_view installationToken,
                            ContentSupport support);

/** The release ID baseContentGame uses. */
inline constexpr std::string_view kBaseContentRelease = "base";

/**
 * The release a launch of `game` plays with `choices`: the one its last
 * chosen official layer makes, or game.release with none chosen. Empty if
 * it chooses a layer the game hasn't got.
 */
std::string contentChoiceRelease(const ContentGame &game, const ContentProfile &choices);

/**
 * A launch's checked choices, waiting for the player's consent to their
 * warnings. Holds no authority: startContentSession checks it all again
 * against fresh observations.
 */
struct ContentSessionReview {
    ContentGame game;
    EffectiveGameCompatibility effective;
    StoredContentProfile profile;
    /** The selected group and each native alternative that could run. */
    InstalledNativeCandidates candidates;

    /** Whether any group that could run needs consent to warnings. */
    bool hasWarnings() const;
    /** The warnings of every group that could run, in plain words. */
    std::vector<std::string> warnings() const;
};

/**
 * Review `profile` for one launch session of `game`.
 * @param sessionToken Fresh for each launch; consent never outlives it.
 * @param observations This game's registered copies, freshly inspected.
 * Fails if the selected group is blocked or the engine can't apply a kind
 * of content it enables. Out is unchanged on failure.
 */
Error prepareContentSession(const ContentGame &game, const StoredContentProfile &profile, std::string_view sessionToken,
                            const std::vector<RegisteredModObservation> &observations, ContentSessionReview &out,
                            ReviewFailure *failure = nullptr);

class ContentCodeReview;

/**
 * What one launch may use: a resolved plan, frozen for the session, and
 * the folders of the mods it names as they were observed at start. An
 * engine reads content only through this; without one it plays the game
 * as it is.
 */
/** A patch to the game's program the player agreed to for a session (reviewContentPatches). */
struct ContentApprovedPatch {
    std::string mod;           ///< the mod's name, as the player was shown it
    std::string name;          ///< the patch's file
    std::string program;       ///< the program it changes, normalized
    std::string programDigest; ///< SHA-256 of the program file it was reviewed with
    std::string digest;        ///< SHA-256 of the patch's file
    ContentCodePatch patch;
};

/** A mod's script the player let run for a session, at the level chosen (reviewContentScripts). */
struct ContentApprovedScript {
    std::string localId;
    std::string mod; ///< the mod's name, as the player was shown it
    std::string digest;
    ContentScriptLevel level = ContentScriptLevel::kNone;
    /** As confirmed: what runs, never the file again. */
    std::shared_ptr<const std::vector<uint8_t>> bytes;
};

class ContentSession {
public:
    const ContentGame &game() const { return _game; }
    const ContentReviewScope &scope() const { return _scope; }
    const ContentLaunchPlan &plan() const { return _plan; }
    /** The profile's translation, or null for the game's own language. */
    const ContentTranslation *translation() const { return _translation ? &*_translation : nullptr; }
    /** The profile's subtitles setting (ContentProfile::subtitles): subtitleChoiceMode says what it shows. */
    const std::string &subtitles() const { return _subtitles; }
    /** The folder of a mod the plan enables, or empty if it enables none by that ID. */
    std::filesystem::path folder(std::string_view localId) const;
    /**
     * The same session with another native mod (empty for none), chosen
     * only among the plan's frozen alternatives: for a game's own mod
     * switch. Never changes the saved profile. Out is unchanged on failure.
     */
    Error selectNative(std::string_view localId, ContentSession &out, ReviewFailure *failure = nullptr) const;
    /**
     * Game code the player agreed to run this session, as its review
     * confirmed the bytes (approveContentCode); null for any other.
     * @param container The logical container the code was reviewed in.
     */
    std::shared_ptr<const std::vector<uint8_t>> approvedCode(std::string_view container, std::string_view name) const;
    /** Patches to the game's program the player agreed to this session, in the order reviewed. */
    const std::vector<ContentApprovedPatch> &approvedPatches() const { return _patches; }
    /** Scripts the player let run this session, in the mods' order. */
    const std::vector<ContentApprovedScript> &approvedScripts() const { return _scripts; }
    /** Whether any code, patch or script was approved. */
    bool hasApprovedCode() const { return !_code.empty() || !_patches.empty() || !_scripts.empty(); }
    /**
     * The SHA-256 of each approved file's bytes, patches' and scripts'
     * too, sorted: what was approved, without where.
     */
    std::vector<std::string> approvedCodeDigests() const;

private:
    friend Error approveContentCode(ContentCodeReview &, const ContentSession &, ContentSession &);
    friend Error startContentSession(const ContentGame &, const ContentSessionReview &, bool,
                                     const std::vector<RegisteredModObservation> &, ContentSession &, ReviewFailure *);
    ContentGame _game;
    ContentReviewScope _scope;
    ContentLaunchPlan _plan;
    std::map<std::string, std::filesystem::path> _folders;
    std::optional<ContentTranslation> _translation;
    std::string _subtitles;
    // By container and normalized name.
    std::map<std::pair<std::string, std::string>, std::shared_ptr<const std::vector<uint8_t>>> _code;
    std::vector<ContentApprovedPatch> _patches;
    std::vector<ContentApprovedScript> _scripts;
};

/**
 * Resolve a reviewed launch against fresh observations.
 * @param game The game as its engine describes it now; refused unless it is
 *        the one reviewed.
 * @param acceptWarnings The player's consent to review.warnings(), for this
 *        session only; without it a group with warnings is refused.
 * Out is unchanged on failure.
 */
Error startContentSession(const ContentGame &game, const ContentSessionReview &review, bool acceptWarnings,
                          const std::vector<RegisteredModObservation> &observations, ContentSession &out,
                          ReviewFailure *failure = nullptr);

} // namespace reluva
