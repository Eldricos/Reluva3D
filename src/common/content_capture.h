// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_package.h"
#include "common/detection.h"
#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/**
 * An install of a game patched outside Reluva, file by file, against the
 * originals the player imported: the game's own folder and its official
 * layers. What differs is a mod made from the install (takeContentCapture);
 * what is the same is left to the originals.
 */
struct ContentCaptureSurvey {
    /** A file the mod would hold. */
    struct File {
        std::string name; ///< as the install has it, '/' between folders
        uint64_t size = 0;
        std::string sha256;
        bool replaces = false; ///< in place of an original of that name
        bool operator==(const File &) const = default;
    };
    std::filesystem::path install;
    /** Files that aren't the same as any original of their name, or have none. */
    std::vector<File> kept;
    /**
     * Files Reluva knows as official (by their size and first 5,000 bytes,
     * detection.h) but has no copy of: the originals still missing, which
     * importing their release or patch would add. Never kept. One with the
     * signature of an original of its name is that original changed: kept.
     */
    std::vector<std::string> missing;
    /**
     * Programs of the game's own changed: never kept, as such a change can
     * take out the game's disc check, which Reluva never does.
     */
    std::vector<std::string> programs;
    /**
     * The player's own files the engine names (a CD key, their settings): never kept,
     * whatever their bytes, so a mod made from an install can't carry them.
     */
    std::vector<std::string> secret;
    /**
     * Files no game owns, that the system writes in any folder (Windows'
     * Thumbs.db and desktop.ini, macOS's .DS_Store): never kept, and never
     * absent.
     */
    std::vector<std::string> system;
    /** Files of the game's own folder that the install doesn't have; a mod can't take them away. */
    std::vector<std::string> absent;
    /** How many of the install's files are the same as an original. */
    size_t same = 0;
    bool operator==(const ContentCaptureSurvey &) const = default;
};

/** What a game's engine says of its files, for a survey. */
struct ContentCaptureRules {
    /** The official files it knows (MetaEngine::officialFiles). */
    std::vector<FileSignature> official;
    /**
     * The player's own files (MetaEngine::secretFiles), by name, '/' between
     * folders. A name ending in '/' is a folder, all of whose files are the
     * player's but for those the same as an original.
     */
    std::vector<std::string> secret = {};
};

/** Whether `name` ('/' between folders, any case) is one `secret` names (ContentCaptureRules::secret). */
bool namedPlayersOwn(const std::vector<std::string> &secret, std::string_view name);

/** Whether `name`'s last part is a file the system writes in any folder (ContentCaptureSurvey::system). */
bool writtenBySystem(std::string_view name);

/**
 * Compare `install` with the originals in `originals` (the game's own
 * folder first, then its official layers' files), file by file by name in
 * any case, and by SHA-256. Refused if the install holds a link, a name a
 * mod can't hold or two names that differ only in case, or more than
 * `limits` allow.
 */
Error surveyContentCapture(const std::filesystem::path &install, const std::vector<std::filesystem::path> &originals,
                           const ContentCaptureRules &rules, ContentCaptureSurvey &out,
                           const ContentPackageLimits &limits = {});

/**
 * Copy `survey`'s kept files into a new folder of `store` as a mod named
 * `name`, unless a folder there holds them already. Each copy is checked
 * against the survey, so an install changed since is refused; the
 * install is left as it is. Nothing is left in `store` on failure.
 * @param folder The folder holding it.
 */
Error takeContentCapture(const std::filesystem::path &store, const ContentCaptureSurvey &survey, std::string_view name,
                         std::filesystem::path &folder);

} // namespace reluva
