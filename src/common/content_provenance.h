// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_signature.h"
#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/**
 * Where the system says a downloaded file came from, as the browser that
 * saved it marked it. A claim only: a browser may leave it out, a copy or
 * an unpacker loses it, and anyone can write one.
 */
struct ContentDownloadMark {
    /** Who keeps such marks: "Windows", "macOS" or "XDG" (Linux browsers). */
    std::string system;
    std::string url;      ///< the file's own address; may be empty
    std::string referrer; ///< the page it was fetched from; may be empty
    bool operator==(const ContentDownloadMark &) const = default;
};

/** One package a mod was imported from. */
struct ContentPackageSource {
    std::string sha256; ///< of the whole package, lowercase hex: certain
    uint64_t bytes = 0;
    std::string fileName;   ///< as the player had it; says nothing of its origin
    int64_t importedAt = 0; ///< seconds since 1970, UTC
    std::optional<ContentDownloadMark> mark;
    /** Its signature, as checked when it was imported; none if it had none. */
    std::optional<ContentSignatureCheck> signature;
    /**
     * Not signed by the key the mod's earlier packages were (unsigned, or
     * another key), until the player accepts it.
     */
    bool signerChanged = false;
    bool operator==(const ContentPackageSource &) const = default;
};

/** An install patched outside Reluva that a mod was captured from (content_capture.h). */
struct ContentCaptureSource {
    std::string folder;     ///< the install's, as the player had it
    int64_t capturedAt = 0; ///< seconds since 1970, UTC
    uint64_t files = 0;     ///< kept in the mod
    bool operator==(const ContentCaptureSource &) const = default;
};

/**
 * What Reluva knows of where one registered mod came from. Kept beside
 * the registry, never in the mod's folder, so no mod can write its own.
 */
struct ContentProvenance {
    /** Oldest first; at most kMaxContentPackageSources. */
    std::vector<ContentPackageSource> packages;
    /** The player's own words on where they got it. */
    std::string note;
    /** The install it was captured from, for a captured mod. */
    std::optional<ContentCaptureSource> capture;
    bool operator==(const ContentProvenance &) const = default;
};

inline constexpr size_t kMaxContentPackageSources = 64;
/** Bytes of a note, a mark's address, a package's file name or an install's folder. */
inline constexpr size_t kMaxContentProvenanceText = 4096;

/**
 * Text Reluva shows as it is: UTF-8, at most kMaxContentProvenanceText
 * bytes, no control characters but, with `lines`, line breaks and tabs.
 */
bool validContentProvenanceText(std::string_view text, bool lines);

/**
 * The download mark the system keeps for `file`, if any: Windows'
 * Zone.Identifier stream, macOS's kMDItemWhereFroms or the XDG origin
 * attributes. Addresses that aren't valid text are left out, and a mark
 * with none left is none.
 */
std::optional<ContentDownloadMark> readContentDownloadMark(const std::filesystem::path &file);

/** A Zone.Identifier stream's HostUrl and ReferrerUrl. */
std::optional<ContentDownloadMark> parseZoneIdentifier(std::string_view text);

/** A kMDItemWhereFroms value: a binary property list of the address, then the page. */
std::optional<ContentDownloadMark> parseWhereFroms(std::span<const uint8_t> bytes);

/**
 * Add `source` to `provenance`, unless the same package, name, mark and
 * signature is there already; past kMaxContentPackageSources the oldest is dropped.
 * @return Whether it changed.
 */
bool addContentPackageSource(ContentProvenance &provenance, ContentPackageSource source);

/**
 * `url` as it may be shared: an http or https address without the parts
 * that can hold what isn't meant to be (a user and password, a query,
 * a fragment); empty if it's none.
 */
std::string shareableContentLink(std::string_view url);

/** Where `localId`'s provenance is kept under `root`. */
std::filesystem::path contentProvenancePath(const std::filesystem::path &root, std::string_view localId);

/** Read a provenance file; none for a file that isn't there. */
Error loadContentProvenance(const std::filesystem::path &file, ContentProvenance &out);

/** Replace a provenance file whole; refused if any text isn't valid. */
Error saveContentProvenance(const std::filesystem::path &file, const ContentProvenance &provenance);

} // namespace reluva
