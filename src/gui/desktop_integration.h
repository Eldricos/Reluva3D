// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "common/config.h"
#include <filesystem>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::desktop {

/** Shared player/viewer data directory, selected before loading configuration. */
std::filesystem::path dataDir();
/** Resolve paths recorded relative to the portable data directory. */
void resolvePortablePaths(Config &config, const std::filesystem::path &root);
/** Record an absolute install path and its portable relative equivalent, if contained in root. */
void setInstallPath(Config &config, const std::string &target, const std::filesystem::path &path,
                    const std::filesystem::path &root);
/** Whether the executable directory contains the portable-mode marker. */
bool portableMode();
/** Change portable mode for the next startup; never move or delete existing data. */
Error setPortableMode(bool enabled);
/** Copy and verify the existing data into a new portable profile, then enable it.
 * Existing profiles and the source are never overwritten. Active logs are excluded.
 */
Error migrateToPortable(const std::filesystem::path &source, const std::atomic<bool> &cancel);
/** Create a desktop shortcut to a configured target, for the player or the viewer, without replacing an existing shortcut. */
Error createShortcut(const std::string &target, const std::string &description, bool viewer,
                     const std::filesystem::path &icon = {}, std::filesystem::path *written = nullptr);
/**
 * Where Reluva puts its games' entries in the system's menu of programs:
 * a Reluva folder in the Start menu's Programs on Windows,
 * `$XDG_DATA_HOME/applications` on Linux, `~/Applications/Reluva` on
 * macOS. Empty when the system doesn't say.
 */
std::filesystem::path menuFolder();
/** As createShortcut, into menuFolder(), made if needed. */
Error createMenuEntry(const std::string &target, const std::string &description, bool viewer,
                      const std::filesystem::path &icon = {}, std::filesystem::path *written = nullptr);
/**
 * Deletes a shortcut Reluva wrote and recorded, if it's still one: in one
 * of `folders`, named "Reluva - ..." with a shortcut's extension, and a
 * .desktop entry, a .lnk, or an app bundle holding only what
 * writeAppBundle put in it. A recorded path can be edited, or come back
 * from elsewhere, so anything else is left as it is. One that's gone
 * already is no error.
 */
Error removeShortcut(const std::filesystem::path &shortcut, const std::vector<std::filesystem::path> &folders);
/** Where removeShortcut may delete: the desktop and menuFolder(). */
std::vector<std::filesystem::path> shortcutFolders();
/**
 * Writes a shortcut that starts `program` with `target` into `folder`,
 * named for `description` ("Reluva - <description>" with what a file name
 * can't hold replaced): a .lnk on Windows, a .desktop entry on Linux,
 * an app bundle from writeAppBundle on macOS. Never replaces a file.
 * @param icon A PNG of the game's icon: named by the Linux entry, and
 *        given to a Windows shortcut as an .ico written beside it (see
 *        writeIconFile); none leaves the system's choice.
 * @param written Where the shortcut went, when it's written.
 */
Error writeShortcut(const std::filesystem::path &folder, const std::filesystem::path &program,
                    const std::string &target, const std::string &description, const std::filesystem::path &icon = {},
                    std::filesystem::path *written = nullptr);
/**
 * Writes `png` (at most 256 pixels square) as a Windows .ico holding that
 * one image, which Windows reads since Vista. Replaces `ico`.
 */
Error writeIconFile(const std::filesystem::path &png, const std::filesystem::path &ico);
#ifndef _WIN32
/**
 * Writes the macOS shortcut: "Reluva - <description>.app", a bundle whose
 * only program is a script that starts `program` with `target`, so Finder,
 * the Dock and Launchpad treat it as an application. Built everywhere but
 * Windows so its tests run on Linux too. Never replaces a file.
 * @param written The bundle's folder, when it's written.
 */
Error writeAppBundle(const std::filesystem::path &folder, const std::filesystem::path &program,
                     const std::string &target, const std::string &description,
                     std::filesystem::path *written = nullptr);
#endif
/** Compare plain numeric stable versions, without contacting the network. */
std::string compareReleaseVersion(const std::string &installedVersion, const std::string &tag, bool &available);
/** Compare a stable release response without contacting the network. */
std::string compareReleaseResponse(const std::string &installed, const std::string &body, bool &available);
/** Whether this build has the HTTPS update transport. */
bool updateCheckAvailable();
/** Why this build has no update checks, for the player; empty when it has them. */
const char *updateCheckMissing();
/** Whether an automatic check is due given persisted Unix seconds and the current build. */
bool updateCheckDue(const Config &config, int64_t now);
/** Persist the result and timestamp in the supplied configuration; caller saves it. */
void recordUpdateCheck(Config &config, int64_t now, const std::string &message, bool success);
/** Check stable releases; success indicates a definitive response, including no published release. */
std::string checkUpdates(bool &available, bool &success, const std::atomic<bool> *cancel = nullptr);
/** Build version from CMake. */
const char *version();

} // namespace reluva::desktop
