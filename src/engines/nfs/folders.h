// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_code.h"
#include "common/content_folder_layer.h"
#include "common/content_folders.h"
#include "common/content_layout.h"
#include "common/content_session.h"
#include "common/text.h"
#include "common/types.h"
#include "engines/engine.h"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::nfs {

/**
 * Where the game's files are. NFS III installs everything but the music
 * (GameData/Audio/pc) and the movies (FeData/movies), which it reads from
 * the CD (docs/engines/nfs/games/nfs3/PLAN.md); NFS II SE leaves its tracks
 * there too (GameData/Tracks/se), and its movies are in FeData/pc/movies.
 */
struct GameFolders {
    std::filesystem::path install;
    std::filesystem::path cd; // empty: no CD's files found
    std::string cdSource;     // how `cd` was found, for messages
    /**
     * A mod profile's folders, read over the install and over the CD as
     * if their files were each's own, lowest first: NFS II SE reads its
     * tracks, music, movies and speech from the CD alone.
     */
    std::vector<ContentFolderLayer> layers;
    /**
     * The patches to the program a mod profile's player agreed to
     * (P6.7): applied once the program is loaded, each only to the
     * program it names, and only as the file it was reviewed with.
     */
    std::vector<ContentApprovedPatch> patches;
    /**
     * NFS III's titles' alphabet for a translation (T31), its bytes from
     * the space, written over the program's own once it's loaded; empty:
     * the program's.
     */
    std::string titleAlphabet;
    /**
     * A translation's code page, which typed letters are given in
     * (GameHost::queueText); unset: keys type as a US keyboard's.
     */
    std::optional<text::CodePage> typedCodePage;
};

/**
 * The folders `session`'s layers read over the install (GameFolders::
 * layers), lowest first, each with the names the profile's per-resource
 * choices leave out of it (applyResourceChoices; the release is the
 * install's own files and the CD's). The game has no mods of its own and
 * Reluva keeps no official layers for it, so only a community mod's
 * folder can be one; anything else fails the start.
 * @param cd The CD's folder (cdFolder), or empty for none.
 * @param unmet Where the choices not applied are told, if given.
 */
Error contentLayers(const ContentSession &session, const std::filesystem::path &install,
                    const std::filesystem::path &cd, std::vector<ContentFolderLayer> &out,
                    std::vector<std::string> *unmet = nullptr);

/**
 * The .viv archives the layers change members of, rebuilt (E5): a layer's
 * folder named as an archive (`GameData/CarModel/<car>/car.viv/`) holds
 * files that replace or join the archive's, as the game can only read
 * whole archives. Each archive is built from the highest whole one (a
 * layer's, else the install's, else the CD's when `cd` isn't empty; none
 * starts it empty) and the member
 * folders above it, in order, as generateContentContainer does, and kept
 * under `cache`. `out` gets one folder per archive to read over every
 * layer, unchanged on failure.
 */
Error generatedLayers(const std::filesystem::path &install, const std::filesystem::path &cd,
                      const std::vector<ContentFolderLayer> &layers, const std::filesystem::path &cache,
                      std::vector<ContentFolderLayer> &out);

/**
 * The patches to the game's programs (`<program>.exe.rpatch` at a mod's
 * top, P6.7) in `session`'s mods, over the programs at the top of the
 * install and, for those it hasn't, of the CD (`cd`, if not empty),
 * reviewed for the player (reviewContentPatches). The host applies the
 * ones agreed to (GameFolders::patches) to the program it loads.
 */
Error reviewPatches(const ContentSession &session, const std::filesystem::path &install,
                    const std::filesystem::path &cd, ContentCodeReview &out);

/**
 * What a mod's script may use in Need for Speed III and II SE (P6.8):
 * sized for the games' own files (the largest, an archive, is about
 * 1.6 MB), and never to write what runs as code, which only the
 * player's agreement to it may add: programs, libraries, patches.
 */
ContentScriptLimits scriptLimits();

/**
 * Run the scripts the player let `session`'s mods run, lowest mod first,
 * each over the CD (`cd`, if not empty), the install and `layers` up to
 * its own mod's, earlier
 * scripts' files included (ContentScriptFiles). The files each writes go
 * into a folder kept under `cache` (keepContentFiles) and placed in
 * `layers` just above its mod's, so the mods above still win. A
 * script's data is kept in `savePath` (contentScriptDataPath). Fails
 * with the first script that does, or whose check() stops the start.
 * @param log Where the scripts' printing goes, each line with its mod.
 */
Error scriptLayers(const ContentSession &session, const std::filesystem::path &install, const std::filesystem::path &cd,
                   const std::filesystem::path &savePath, const std::filesystem::path &cache,
                   std::vector<ContentFolderLayer> &layers, std::vector<std::string> &log);

/**
 * A mod profile's first start: its save folder (`own`) gets a copy of
 * the game's settings from the save folder played without a profile
 * (`shared`), where it has them, so the profile starts as the game was
 * set up; records start afresh. Never over the profile's own, and
 * nothing at all if either folder is empty. The game's writes are kept
 * in the save folder's "game" (Need for Speed III's
 * FeData/config/config.dat; NFS II SE's are elsewhere and aren't copied).
 */
void startSettingsFrom(const std::filesystem::path &own, const std::filesystem::path &shared);

/**
 * The CD's folder the game will be given (findFolders, by `target`'s
 * settings and game), or empty if there's none or it's the install
 * itself, whose files are read already.
 */
std::filesystem::path cdFolder(const GameTarget &target);

/**
 * A start under a mod profile (`target.content`): the folders read over
 * the install (contentLayers, its scripts' (scriptLayers), then
 * generatedLayers', kept in the profile's folder), the profile's settings
 * started as the game's (startSettingsFrom), and the patches agreed to
 * for its programs. Without a profile, the official layers the game
 * plays (`target.official`) alone.
 */
Error startContent(const GameTarget &target, ContentFolderStart &out, std::vector<std::string> *unmet = nullptr);

/**
 * Where Need for Speed III's mods put their files (P6.9d): under its
 * GameData and FeData, a car as a folder of GameData/CarModel with its
 * car.viv (replacing one of `install`'s, or under a name of its own), a
 * track as one of `install`'s GameData/Tracks/trkNNN with its .frd.
 */
ContentLayout nfs3ContentLayout(const std::filesystem::path &install);

/** Whether a folder holds the CD's music (.mus files in GameData/Audio/pc). */
bool hasCdFiles(const std::filesystem::path &dir);

/**
 * The CD's folder for an install, the first of:
 * - the target's `cdpath` setting (relative to the install if not absolute);
 *   when it is set but lacks the CD's files, no CD is used at all;
 * - the install itself, when the CD's files were copied into it or the
 *   game was added from the CD;
 * - a folder beside the install with the game's executable and the CD's
 *   files (a copy of the CD next to the install).
 */
GameFolders findFolders(const std::filesystem::path &install, const std::map<std::string, std::string> &settings,
                        const char *executable);

/**
 * The track folders (GameData/Tracks/trkNNN) and car folders (GameData/
 * CarModel/`<car>` with a car.viv, the Traffic folder left out) in an
 * install, sorted by name.
 */
///@{
std::vector<std::string> trackFolders(const std::filesystem::path &install);
std::vector<std::string> carFolders(const std::filesystem::path &install);
///@}

/**
 * The files in `relative` under `dir` whose extension is `extension`
 * (".mus", given in lower case), ignoring the files' case, sorted; empty
 * if the folder isn't there or `dir` is empty.
 */
std::vector<std::string> filesWithExtension(const std::filesystem::path &dir, const char *relative,
                                            const char *extension);

} // namespace reluva::nfs
