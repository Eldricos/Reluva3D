// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <filesystem>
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
 * `text` with the user's home folder written `~`, so a report names no
 * account; `home` empty leaves it as it is.
 */
std::string hideHome(std::string text, const std::string &home);

} // namespace reluva::sysinfo
