// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_profile.h"
#include "common/content_session.h"
#include "common/content_stack.h"
#include "common/detection.h"
#include "common/types.h"
#include "common/vcdiff.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** One file an official layer adds or replaces, sealed when it was stored. */
struct OfficialLayerFile {
    std::string name; ///< as the game names it, '/' separated
    uint64_t size = 0;
    std::string sha256; ///< lowercase hex
    bool operator==(const OfficialLayerFile &) const = default;
};

/**
 * What an official layer is and does to the release below it: a game's
 * base files, a patch, an expansion or bonus content. Written by Reluva
 * when it stores the layer, from what the engine recognized; never from
 * a mod's or a download's own description.
 */
struct OfficialLayerManifest {
    std::string id; ///< validContentId, unique in its store
    ContentKind kind = ContentKind::kOfficialPatch;
    std::string sourceRelease;            ///< the release it applies to; empty for the base
    std::string resultRelease;            ///< the release it makes
    std::vector<OfficialLayerFile> files; ///< sorted by normalized name
    /** Names (a trailing '/' for a folder's contents) it removes from the releases below. */
    std::vector<std::string> deletions;
    /** Names below it given a new name: from, to. */
    std::map<std::string, std::string> renames;
    /** The release's programs by role ("sp-game", say): the name each runs from. */
    std::map<std::string, std::string> executables;
    bool operator==(const OfficialLayerManifest &) const = default;
};

/** Ids, kinds, names, sizes and digests well formed, and no name twice (ignoring case). */
Error validateOfficialLayerManifest(const OfficialLayerManifest &manifest);
/** The manifest as stored (layer.ini): one canonical text for one manifest. */
std::string encodeOfficialLayerManifest(const OfficialLayerManifest &manifest);
/** Reads a stored manifest; fails on anything it doesn't know, leaving `out` unchanged. */
Error decodeOfficialLayerManifest(std::string_view text, OfficialLayerManifest &out);
/**
 * The layer's identity as installation evidence
 * (OfficialInstallationEvidence::layerTokens): "sha256:" and the digest
 * of its encoded manifest, so it covers every file's digest.
 */
std::string officialLayerToken(const OfficialLayerManifest &manifest);

/** A file to store in a layer: where it goes, and how to write it there. */
struct OfficialLayerSource {
    std::string name;
    /** Writes the file's bytes to `to`, a new file in the store's staging folder. */
    std::function<Error(const std::filesystem::path &to)> write;
    /** Its SHA-256, when the engine's catalog knows it: refused if the bytes differ. */
    std::optional<std::string> sha256 = std::nullopt;
};

/**
 * A file a layer makes from one of the release below it and a binary
 * difference (VCDIFF), as a patch that ships differences does: the layer
 * then holds the whole file it makes.
 */
struct OfficialDeltaFile {
    std::string name; ///< in the layer
    /** The file it changes: the release below's (its install's or a layer's). */
    std::filesystem::path base;
    /** The base the difference was made from, as the engine's evidence knows it. */
    std::string baseSha256;
    std::filesystem::path delta;
    /** What it makes, when the engine's catalog knows it. */
    std::optional<std::string> sha256 = std::nullopt;
    /** The engine's budget for its own patches. */
    VcdiffLimits limits = {};
};

/**
 * The source storeOfficialLayer makes `file` from: refused unless its
 * base has `baseSha256`, then the difference applied to it. A base or
 * difference that changes while it is applied isn't caught by this; a
 * known `sha256` is.
 */
OfficialLayerSource officialDeltaSource(OfficialDeltaFile file);

/**
 * The source of a layer's file `name` that writes `file`, one of `plan`'s
 * (writeImportFile): an add-on read the way an import reads it, from a
 * folder, a patch's installer or a cabinet, stored as a layer.
 */
OfficialLayerSource importLayerSource(std::shared_ptr<const ImportPlan> plan, const ImportPlan::File &file,
                                      std::string name);

/** A layer to store: the manifest's fields but its files, given as sources. */
struct OfficialLayerPlan {
    std::string id;
    ContentKind kind = ContentKind::kOfficialPatch;
    std::string sourceRelease;
    std::string resultRelease;
    std::vector<OfficialLayerSource> files;
    std::vector<std::string> deletions;
    std::map<std::string, std::string> renames;
    std::map<std::string, std::string> executables;
};

/**
 * Store a layer in `store` (a folder of Reluva's, one layer to a folder):
 * every file written into a staging folder, sized and hashed there, its
 * manifest written, then the folder put in place in one rename. A layer
 * already stored with the same files is kept and returned; one with the
 * same id and different files is refused. On failure nothing is left.
 */
Error storeOfficialLayer(const std::filesystem::path &store, const OfficialLayerPlan &plan, OfficialLayerManifest &out);

/** How much of a stored layer to check against its manifest. */
enum class OfficialLayerCheck {
    kSizes,  ///< every file there with its size, and nothing else: before each launch
    kHashes, ///< and every file's SHA-256: after import, or when asked
};

/**
 * Read a stored layer's manifest and check its files against it. Links,
 * missing or extra files, and changed sizes (or, with kHashes, bytes)
 * fail; `out` is unchanged then.
 */
Error checkOfficialLayer(const std::filesystem::path &store, std::string_view id, OfficialLayerCheck check,
                         OfficialLayerManifest &out);

/** The ids of the layers in `store`, sorted; staging folders and others aren't listed. */
Error listOfficialLayers(const std::filesystem::path &store, std::vector<std::string> &out);

/** The folder a stored layer's files are in. */
std::filesystem::path officialLayerFiles(const std::filesystem::path &store, std::string_view id);

/**
 * A checked layer as a launch plan's official content: its files' folder,
 * releases and changes to what is below it. Which layers it needs or
 * conflicts with are the engine's catalog's to add.
 */
OfficialContent officialContentFromLayer(const std::filesystem::path &store, const OfficialLayerManifest &manifest);

/** A file of a game's folder that belongs to a layer: its name there, and where it is. */
struct OfficialLayerMove {
    std::string name;
    std::filesystem::path from;
};

/**
 * A layer a game's own folder holds (a patch applied into it, say), to be
 * kept as a layer instead. plan.files is filled from `files`.
 */
struct OfficialLayerSplit {
    OfficialLayerPlan plan;
    std::vector<OfficialLayerMove> files;
};

/**
 * Move `splits`' files out of a game's folder into layers in `store`: each
 * stored as storeOfficialLayer stores it, every one then checked to the
 * byte, and only then are the files removed from the folder (and a file's
 * own folder, if that leaves it empty). Nothing is removed until every
 * layer is stored; a second try keeps a layer already stored with the same
 * files.
 */
Error splitOfficialLayers(const std::filesystem::path &store, std::vector<OfficialLayerSplit> splits,
                          std::vector<OfficialLayerManifest> &out);

/** A stored layer a game was given without, and why. */
struct OfficialLayerProblem {
    std::string id;
    std::string reason;
    bool operator==(const OfficialLayerProblem &) const = default;
};

/**
 * Give `game` the patches and expansions in `store` whose files still
 * check (sizes): each as a step from its source release to its result,
 * those releases, and its token as evidence that it is there. A layer
 * that fails its check, has an id the game already has, is a base or
 * bonus layer (which no profile applies yet), or would close a loop with
 * the layers before it (in id order) is left out and listed in
 * `problems`. No store adds nothing.
 */
Error addOfficialLayers(const std::filesystem::path &store, ContentGame &game,
                        std::vector<OfficialLayerProblem> &problems);

/** A release a profile can choose, and the layers that make it, in order. */
struct OfficialReleaseChoice {
    std::string release;
    std::vector<std::string> layers;
    bool operator==(const OfficialReleaseChoice &) const = default;
};

/**
 * The releases `game` can be played as: its own, with no layers, then
 * each release its layers reach, made the way the resolver would (the
 * fewest layers), sorted by release.
 */
Error officialReleaseChoices(const ContentGame &game, std::vector<OfficialReleaseChoice> &out);

} // namespace reluva
