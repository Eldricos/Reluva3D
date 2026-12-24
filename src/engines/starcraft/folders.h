// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace reluva::starcraft {

/** Whether Brood War is installed in the game's folder. */
bool hasExpansion(const std::filesystem::path &install);

/**
 * The folders with the CDs' INSTALL.EXE, which the game reads its campaigns,
 * music and movies from, Brood War's first if that's installed: each the
 * target's setting (`cdpath` and `broodwarcdpath`, relative to the install
 * if not absolute), or else the folder in the install where the import puts
 * it. Those that aren't there are left out.
 */
std::vector<std::filesystem::path> findCds(const std::filesystem::path &install,
                                           const std::map<std::string, std::string> &settings);

/** Why the game in `install` can't be played without a CD's file, for the player; "" when one is there. */
std::string missingCd(const std::filesystem::path &install, const std::map<std::string, std::string> &settings);

/** What an install with Brood War plays without, one CD of its two not there; "" when nothing. */
std::string missingCampaigns(const std::filesystem::path &install);

/** The games in a folder. */
using Detect = std::function<std::vector<DetectedGame>(const std::filesystem::path &)>;

/**
 * The import of the game installed in `source` or in a folder directly in
 * it: its files, and each CD's INSTALL.EXE when the CD, a copy or its image
 * is in one of those folders. From a CD alone, a plan that waits for the
 * installed game.
 * @param game What the plan is for until the install's release is known.
 */
std::vector<ImportPlan> planImport(const std::filesystem::path &source, const DetectedGame &game, const Detect &detect);

/** Adds what the plan waits for: the installed game, or a CD's file from the CD, a copy of it or its image. */
bool addToImport(ImportPlan &plan, const std::filesystem::path &source, const Detect &detect, std::string &message);

} // namespace reluva::starcraft
