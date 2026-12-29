// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_code.h"
#include "common/content_folder_layer.h"
#include "common/content_script.h"
#include "common/content_session.h"
#include "common/types.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/**
 * Mod profiles for a game whose own program reads its files (P7.4): its
 * mods' folders read as plain folders over its release's, as a hosted
 * program's drives show them (x86::Win32Process::Drive::layers). The
 * release is one or more folders, the first's files over the next's: an
 * install over its CD's copy. An empty folder among them stands for none.
 */
using ContentRelease = std::vector<std::filesystem::path>;

/**
 * Whether a folder has a file by its normalized name, as the game finds
 * it, beyond a file of that name: a member of an archive in it, say.
 */
using ContentFolderSupplies = std::function<bool(const std::filesystem::path &folder, std::string_view name)>;

/**
 * What a hosted game's start takes from its mod profile, in the one step
 * its engine's run and content check share (each engine's startContent):
 * both empty without a profile.
 */
struct ContentFolderStart {
    /** Read over the release, lowest first. */
    std::vector<ContentFolderLayer> layers;
    /** To the game's programs, as the player agreed to them. */
    std::vector<ContentApprovedPatch> patches;
};

/**
 * `layers` as a drive whose root is `root`, a folder in `release`, reads
 * them: each one's folder of that path, with the names it hides there.
 * None if `root` isn't in `release`; if `root` is the release's top
 * itself, they are as they are.
 */
std::vector<ContentFolderLayer> driveLayers(const std::vector<ContentFolderLayer> &layers,
                                            const std::filesystem::path &release, const std::filesystem::path &root);

/**
 * The folders `session`'s mods are read as, over `release`, lowest
 * first, each with the names the profile's per-resource choices leave out
 * of it (applyResourceChoices; the release's file is any of its folders').
 * Only a community mod's folder, a compatibility patch or an official
 * layer that only adds and replaces files (an add-on kept apart, P9.2)
 * can be one: the games have no mods of their own; anything else fails,
 * naming `game`.
 * @param supplies What else a folder has, beyond its files; may be null.
 * @param unmet Where the choices not applied are told, if given.
 */
Error contentFolderLayers(const ContentSession &session, const ContentRelease &release, const std::string &game,
                          const ContentFolderSupplies &supplies, std::vector<ContentFolderLayer> &out,
                          std::vector<std::string> *unmet = nullptr);

/**
 * The folders `official` is read as without a profile
 * (ContentManager::vanillaLaunch, GameTarget::official), lowest first;
 * one that removes or renames files fails, naming `game`.
 */
Error officialFolderLayers(const std::vector<OfficialContent> &official, const std::string &game,
                           std::vector<ContentFolderLayer> &out);

/**
 * Where a program whose own `mapPath` finds its files (not drives) reads
 * `relative` ('/' or '\\' between names, any case) with `layers` over
 * `release`: the highest layer's file or folder of that name, then the
 * release's. A layer's manifest and staging names, and the names it
 * hides, are never a layer's; nothing if none has it. A folder is the
 * first that has one: its listing isn't merged.
 */
std::optional<std::filesystem::path> findLayeredPath(const std::filesystem::path &release,
                                                     const std::vector<ContentFolderLayer> &layers,
                                                     std::string_view relative);

/**
 * The patches to the game's programs (`<program>.rpatch` at a mod's top,
 * P6.7) in `session`'s mods, over the programs at the top of the
 * release's folders, the first's over the next's, reviewed for the
 * player (reviewContentPatches). A host applies the ones agreed to as it
 * loads each (x86::applyContentPatches).
 * @param isProgram Which names, normalized, are the game's programs.
 * @param below Programs the game loads from below its top (an archive's
 *        members, a folder's files), each by the name at its own top, as
 *        a patch names it; under the release's own, which take a name
 *        first, as a loader that looks there first does.
 */
Error reviewFolderPatches(const ContentSession &session, const ContentRelease &release,
                          const std::function<bool(std::string_view)> &isProgram, ContentCodeReview &out,
                          std::vector<std::unique_ptr<Archive>> below = {});

/**
 * What a mod's script of the layer `top` reads (P6.8): `layers` up to
 * it, highest first, then the release's folders, each by any case; a
 * layer's hidden names, its manifest and staging names are never seen.
 */
ContentScriptFiles contentFolderScriptFiles(const ContentRelease &release,
                                            const std::vector<ContentFolderLayer> &layers, size_t top);

/** Where a game's mods' scripts run, and with what. */
struct ContentFolderScripts {
    ContentScriptLimits limits;
    /** The engine's id, for the cache's keys (ContentCacheDescriptor). */
    std::string engine;
    /** The profile's save folder, where each script's data is kept (contentScriptDataPath). */
    std::filesystem::path savePath;
    /** Where the files the scripts write are kept (keepContentFiles). */
    std::filesystem::path cache;
};

/**
 * Run the scripts the player let `session`'s mods run, lowest mod first,
 * each over the release and `layers` up to its own mod's, earlier
 * scripts' files included (contentFolderScriptFiles). The files each
 * writes go into a folder kept under `run.cache` and placed in `layers`
 * just above its mod's, so the mods above still win. Fails with the
 * first script that does, or whose check() stops the start, `layers`
 * unchanged.
 * @param log Where the scripts' printing goes, each line with its mod.
 */
Error runContentFolderScripts(const ContentSession &session, const ContentRelease &release,
                              const ContentFolderScripts &run, std::vector<ContentFolderLayer> &layers,
                              std::vector<std::string> &log);

} // namespace reluva
