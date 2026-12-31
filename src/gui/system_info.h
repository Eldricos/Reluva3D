// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <ctime>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

struct SDL_Renderer;

namespace reluva::sysinfo {

/** One heading of the system information, with its fields in order. */
struct Section {
    std::string title;
    std::vector<std::pair<std::string, std::string>> fields;
};

/**
 * What a bug report needs to know about this computer and this build:
 * Reluva's version and build options, the system, SDL's drivers, the
 * renderer and its GPU, displays, controllers, the data folder.
 * @param renderer The launcher's, for its GPU; none leaves those fields out.
 */
std::vector<Section> gather(SDL_Renderer *renderer, const std::filesystem::path &dataFolder);
/** The sections as plain text, for the clipboard or a report. */
std::string text(const std::vector<Section> &sections);
/**
 * `text` with the user's home folder written `~`, and the account name
 * (the home folder's own name) written `<user>` wherever it's a whole
 * folder name, so a report names no account; `home` empty leaves it as
 * it is.
 */
std::string hideHome(std::string text, const std::string &home);

/** A titled block of a diagnostic report: a game's settings, a log. */
struct ReportPart {
    std::string title;
    std::string text;
};

/**
 * A game's settings as a report lists them, one `  key = value` line
 * each: none of the launcher's own state (searches, collections, window
 * places), which says nothing of a game's problem and can be personal,
 * and none of `secrets` (GameOption::secret), the player's own keys.
 */
std::string settingsText(const std::map<std::string, std::string> &settings, const std::set<std::string> &secrets);

/**
 * A diagnostic report for a bug report: the system information, then each
 * part, with the home folder written `~` throughout (hideHome).
 */
std::string report(const std::vector<Section> &sections, const std::vector<ReportPart> &parts, const std::string &home);
/**
 * Saves a report as `reluva-report-<date-time>.txt` in `folder`, made if
 * needed, never replacing a file.
 * @param written Where it went, when it's saved.
 */
Error saveReport(const std::filesystem::path &folder, const std::string &text, std::time_t when,
                 std::filesystem::path *written = nullptr);

} // namespace reluva::sysinfo
