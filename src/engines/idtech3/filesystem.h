// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_code.h"
#include "common/content_native.h"
#include "common/content_script.h"
#include "common/content_search.h"
#include "common/text.h"
#include "common/types.h"
#include "engines/engine.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::idtech3 {

struct GameInfo;

/**
 * How many archives one game folder may add; game folders mounted later
 * get priorities above every archive of earlier ones.
 */
constexpr int kPrioritiesPerGameDir = 1000;

/**
 * Adds one game folder of an install (the base game's, or a mod's) to the
 * search set, the way id Tech 3 games search their files (see
 * docs/engines/idtech3/formats/pk3.md): loose files first, then the folder's .pk3
 * files, later names (compared in upper case) before earlier ones, so
 * pak1.pk3 overrides pak0.pk3 and pak_x.pk3 overrides paka.pk3.
 *
 * A .pk3 that can't be opened is skipped and reported in `warnings`; a
 * missing folder, or one with kPrioritiesPerGameDir paks or more, is an
 * error.
 * @param layer Orders game folders, higher searched first: mountGame gives
 *        the base game's 0 and 1, a mod's 2 and 3.
 * @param skip Paks left out (lower case): the Expansion Pack's, when it
 *        isn't wanted.
 */
Error mountGameDir(SearchSet &set, const std::filesystem::path &install, std::string_view gameDir, int layer,
                   std::vector<std::string> &warnings, const std::vector<std::string> &skip = {});
/**
 * One game folder's archives, ranked within the folder as mountGameDir
 * places them: its .pk3 files from 1 up, in search order, and its loose
 * files at kPrioritiesPerGameDir - 2, below a mod's script's files.
 * @param modFolder Read the loose files as a registered mod's
 *        (ModDirectoryArchive: its Reluva manifest hidden, links refused).
 */
Error openGameFolder(const std::filesystem::path &dir, bool modFolder, std::vector<std::string> &warnings,
                     const std::vector<std::string> &skip, std::vector<ContentLayerArchive> &out);

/**
 * The paks for downloaded paks (and the like) start at this priority, above
 * every game folder mountGame or mountContentGame adds.
 */
constexpr int kDownloadPriority = 1000000 * kPrioritiesPerGameDir;
/**
 * Replaces what `set` holds with the game's files, as Elite Force's engines
 * search them: the base game's folder in the install, then `official`'s
 * layers (each its own game folder, openOfficialLayer), then the base
 * game's folder in the home folder (Reluva's save folder for the game, if
 * any), then the mod's (if one is given) in each, later ones searched
 * first. The base game's install folder must be there; the rest are added
 * if they are. `skip` applies to the base game's install folder. On
 * failure `set` is left as it was.
 */
Error mountGame(SearchSet &set, const std::filesystem::path &install, const std::filesystem::path &home,
                std::string_view baseDir, std::string_view mod, std::vector<std::string> &warnings,
                const std::vector<std::string> &skip = {}, const std::vector<OfficialContent> &official = {});
/**
 * An official layer's game folder (`baseDir` in its files) as
 * openGameFolder opens a mod's; nothing for a layer without one.
 */
Error openOfficialLayer(const ContentSearchLayer &layer, std::string_view baseDir, std::vector<std::string> &warnings,
                        std::vector<ContentLayerArchive> &out);
/**
 * The folder single player's DLLs run from when official layers name them
 * (kSpGameRole): a layer's, or the install's own (singlePlayerDir); none
 * named leaves `out` empty, for the engine's own choice.
 */
Error officialSinglePlayerDir(const std::vector<OfficialContent> &official, const std::filesystem::path &install,
                              const GameInfo &game, std::optional<std::filesystem::path> &out);
/**
 * The folder single player's DLLs run from in a session: the official
 * layers' (officialSinglePlayerDir), else the install's for the
 * Expansion Pack setting (singlePlayerDir).
 */
Error playedSinglePlayerDir(const std::vector<OfficialContent> &official, const std::filesystem::path &install,
                            const GameInfo &game, bool expansion, std::filesystem::path &out);
/**
 * Add to `review` the mods' patches to single player's DLLs (G4): each
 * `<dll>.rpatch` at the top of a mod's folder, against the DLL of that
 * name in `singlePlayer` (playedSinglePlayerDir), as reviewContentPatches
 * reviews them. Fails only as that does.
 */
Error reviewSinglePlayerPatches(const ContentSession &session, const std::filesystem::path &singlePlayer,
                                const GameInfo &game, ContentCodeReview &review);
/**
 * A name fs_game may take: a single folder's name, not the base game's (any
 * case) and not starting with '.'; empty if it's none (the game itself).
 */
std::string modFolderName(std::string_view value, std::string_view baseDir);
/**
 * How fs_game names a registered mod: its folder's name, refused if
 * modFolderName wouldn't take it (the base game's, say).
 */
NativeContentNamer nativeModNamer(std::string baseDir);
/**
 * Whether a (normalized) name is game code the engine runs: Holomatch's
 * .qvm files under vm/. Single player's DLLs are read from the install,
 * never the search set.
 */
bool isGameCode(std::string_view name);
/**
 * The folders of files mods' scripts wrote (runContentScripts), by the
 * layer of the mod whose script wrote each ("mod:<local ID>").
 */
using ScriptFolders = std::map<std::string, std::filesystem::path>;

/**
 * mountGame for a launch session (docs/common/content-system.md): the base
 * game's folders as mountGame mounts them, then the session's layers, each
 * a game folder of its own from layer 2 in increasing priority, then the
 * home folder's copy of the selected mod's folder. Nothing the session
 * leaves out is mounted, the install's other mod folders included. A
 * mod's game code (isGameCode) is left out too, unless the player agreed
 * to run it (approveContentCode): then it's read from what they agreed to.
 * What a mod's script wrote (`scripts`) is read just above its mod's own
 * files, so the mods above still win.
 */
Error mountContentGame(SearchSet &set, const std::filesystem::path &install, const std::filesystem::path &home,
                       std::string_view baseDir, const NativeContentBridge &content, std::vector<std::string> &warnings,
                       const std::vector<std::string> &skip = {}, const ScriptFolders &scripts = {});
/**
 * What a mod's script may use in Elite Force (P7.2c): sized for its
 * files (its largest, a pak's map, is under 16 MB), and never to write
 * what runs as code or is read as a pak.
 */
ContentScriptLimits scriptLimits();
/**
 * Run the scripts the player let the session's mods run, lowest mod
 * first, each reading the game's files as they are under its mod
 * (mountContentGame up to its mod's layer, earlier scripts' files
 * included). The files each writes are kept in a folder under `cache`
 * (keepContentFiles), given in `out` for mountContentGame; a script's data
 * is kept in `home` (contentScriptDataPath). Fails with the first script
 * that does, or whose check() stops the start.
 * @param log Where the scripts' printing goes, each line with its mod.
 */
Error runContentScripts(const NativeContentBridge &content, const std::filesystem::path &install,
                        const std::filesystem::path &home, std::string_view baseDir, const std::filesystem::path &cache,
                        ScriptFolders &out, std::vector<std::string> &log);
/**
 * Where a mod's own files go in a game's save folder (its saves, settings,
 * screenshots): mods/`mod`; the save folder itself for none.
 */
std::filesystem::path modSavePath(const std::filesystem::path &savePath, std::string_view mod);
/**
 * The mod a game starts with: with a mod profile bound to `content`, its
 * native mod; else `setting`, the entry's *Mod* (as the original's
 * +set fs_game), as modFolderName takes it.
 */
std::string startingMod(const NativeContentBridge &content, std::string_view setting, std::string_view baseDir);
/**
 * The mod to play once the menus set fs_game to `value` and restarted.
 * With a mod profile, only one of its own (selected in `content`), else
 * the one played still, `refused` saying why; without, `value` as
 * modFolderName takes it.
 */
std::string switchedMod(NativeContentBridge &content, std::string_view value, std::string_view baseDir,
                        std::string &refused);
/**
 * What an Elite Force start gives its game (P8.4a), as the client's
 * Session and the content check both take it.
 */
struct ContentGameStart {
    /** Bound to the target's profile; inactive without one. */
    NativeContentBridge content;
    /** What its mods' scripts wrote. */
    ScriptFolders scripts;
    /** startingMod's. */
    std::string mod;
    /** False when the entry's *expansion* setting is "0". */
    bool expansion = true;
    /** Paks left out: the Expansion Pack's, without it. */
    std::vector<std::string> skip;
    /** Single player's code (playedSinglePlayerDir). */
    std::filesystem::path singlePlayer;
    /** To single player's and the game's code, as the player agreed to them. */
    std::vector<ContentApprovedPatch> patches;
};
/**
 * bindContent, then run the profile's mods' scripts (their cache in the
 * save folder's "cache"). `out` is cleared first.
 * @param log Where the scripts' printing goes.
 */
Error startContent(const GameTarget &target, const GameInfo &game, ContentGameStart &out,
                   std::vector<std::string> &log);
/**
 * Bind `target`'s profile, if it has one, and find its mod and single
 * player's code, as a start does, but run no script: what its saves are
 * listed by. `out` is cleared first, and left so on failure.
 */
Error bindContent(const GameTarget &target, const GameInfo &game, ContentGameStart &out);
/**
 * Mount what `start` started, playing `mod` (start.mod, or one switched
 * to): mountContentGame with a profile, its translation over it
 * (eliteforce::translateMounted), else mountGame.
 * @param typed Given the code page of the translation's text where not
 *     null, as translateMounted gives it.
 */
Error mountStarted(SearchSet &set, const GameTarget &target, const GameInfo &game, const ContentGameStart &start,
                   std::string_view mod, std::vector<std::string> &warnings,
                   std::optional<text::CodePage> *typed = nullptr);
/** Where a start's settings are kept, and the launcher's for it. */
struct StartedSettings {
    /** Written to: the mod's save folder, or the game's (a profile's own under one). */
    std::filesystem::path own;
    /** Read from now (settingsFolder): `own`, else the game's, else the game's outside any profile. */
    std::filesystem::path from;
    /** The launcher's settings for the target: its actions' keys among them. */
    std::map<std::string, std::string> launcher;
};
/** The settings `target` is played with, playing `mod` (empty: the game itself). */
StartedSettings startedSettings(const GameTarget &target, std::string_view mod);
/**
 * The digest of what `start` plays with `mod` mounted (P6.3): its
 * profile's, or without one the official layers' and `mod`'s folder in
 * the install. Empty, and logged, if it can't be worked out.
 */
std::string startedFingerprint(const GameTarget &target, const ContentGameStart &start, std::string_view mod);
/**
 * Why a server playing `serverMod` (empty: no mod) isn't joined, or empty
 * if it may be: refused when `allowed` (the client's modAllowed) is set
 * and says no.
 */
std::string serverModRefusal(const std::function<bool(const std::string &mod)> &allowed, const std::string &serverMod);
/**
 * Where a game's settings are read from: `own`, the mod's or the game's
 * save folder; until that has a reluva.cfg, the game's (`home`) for a
 * mod (`gameDir` set); and until that has one, `shared`, the game's
 * outside any mod profile.
 */
std::filesystem::path settingsFolder(const std::filesystem::path &own, std::string_view gameDir,
                                     const std::filesystem::path &home, const std::filesystem::path &shared);

/**
 * The game code a session would run that the game didn't ship with, as
 * mountContentGame finds it: its mods', and what is in its save folder
 * `home` (downloaded from servers), in the base game's folder and each
 * native mod's the session may switch to.
 */
Error reviewGameCode(const ContentSession &session, const std::filesystem::path &home, std::string_view baseDir,
                     ContentCodeReview &out);
/** The container (gateContentCode) of an archive opened from the save folder `home`. */
std::string homeCodeContainer(const std::filesystem::path &home, const Archive &archive);

/** A mod folder: its name, and its description to show. */
struct ModFolder {
    std::string name;
    std::string description;
};
/**
 * The mods an install holds, as Elite Force's engines list them for
 * "$modlist" (FS_GetFileList; 1.2's and the Expansion Pack's alike): the
 * install's folders but the base game's and those starting with '.', that
 * hold a .pk3 of their own, in Windows' order (fs::windowsNameLess); each
 * with the first 48 bytes of its description.txt, or its name.
 */
std::vector<ModFolder> listMods(const std::filesystem::path &install, std::string_view baseDir);
/** What "$modlist" gives under a session: only its mods, described as listMods describes them. */
std::vector<ModFolder> listContentMods(const NativeContentBridge &content);
/**
 * The mods into a buffer of `size` bytes as the engines write it: each
 * mod's name and description, each with its NUL, stopping at the first
 * that would leave 2 bytes or fewer.
 * @return How many were written.
 */
uint32_t packModList(const std::vector<ModFolder> &mods, uint32_t size, std::vector<uint8_t> &out);

} // namespace reluva::idtech3
