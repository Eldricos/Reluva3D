// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** The capability an engine's ContentGame lists when it runs mods' scripts (G5). */
inline constexpr std::string_view kContentScriptCapability = "content-script";

/** A mod's script: this file at the top of its folder, normalized; one a mod. */
inline constexpr std::string_view kContentScriptName = "reluva.mod.lua";

/**
 * What a script may do, each level all of the one below too. The script
 * says the level it wants; the player chooses the level it gets.
 */
enum class ContentScriptLevel {
    kNone,     ///< it doesn't run
    kContent,  ///< read the game's and the mods' files, write files over them
    kSettings, ///< and have settings on the mod's page, keep its own data, stop a start that can't work
};

/** The level's word in a script's header ("content"), or "none". */
const char *contentScriptLevelName(ContentScriptLevel level);

/** What the level lets a script do, for the player. */
const char *contentScriptLevelDescription(ContentScriptLevel level);

/**
 * The most a script may use, set by each engine: for safety, and for
 * what the game itself can take. A script past any of them fails.
 */
struct ContentScriptLimits {
    size_t scriptBytes = 0; ///< the script's file
    size_t memoryBytes = 0; ///< everything the script holds at once
    /** Lua instructions and pattern-matching steps, together. */
    uint64_t steps = 0;
    uint64_t readBytes = 0; ///< every file read, together
    uint32_t readFiles = 0;
    uint64_t writeBytes = 0; ///< the files it leaves written, together
    uint32_t writeFiles = 0;
    uint32_t options = 0;
    size_t storedBytes = 0; ///< its kept data, names and values together
    /** The names (normalized) the game may be given; RMS's own and scripts never are. */
    std::function<bool(std::string_view)> writable;
};

/**
 * Read a script's header, its first two lines: `-- reluva-script 1`, then
 * `-- level content` or `-- level settings` (the level it wants), each
 * ending in LF or CR LF. They are Lua comments, so the file is Lua as
 * it is. `wants` is unchanged on failure.
 */
Error parseContentScriptHeader(std::span<const uint8_t> script, ContentScriptLevel &wants);

/** A setting a script gives its mod's page (reluva.option). */
struct ContentScriptOption {
    enum class Kind { kToggle, kNumber, kChoice };
    std::string id; ///< 1 to 32 of a-z, 0-9 and _
    std::string label;
    Kind kind = Kind::kToggle;
    /** As kept: "1" or "0", a number as Lua writes it, or one of `choices`. */
    std::string defaultValue;
    double min = 0; ///< a number's range
    double max = 0;
    std::vector<std::string> choices;
    bool operator==(const ContentScriptOption &) const = default;
};

/** Whether `value` is one `option` can have, as kept. */
bool validContentScriptValue(const ContentScriptOption &option, const std::string &value);

/**
 * The game's files as a script sees them: those under its mod, its mod's
 * and earlier scripts' own included. Names are normalized.
 */
struct ContentScriptFiles {
    /**
     * A file's bytes, at most `limit` of them (more fails); nullopt in
     * `out` where there's no such file.
     */
    std::function<Error(const std::string &name, uint64_t limit, std::optional<std::vector<uint8_t>> &out)> read;
    /** What's in a folder ("" for the top, else ending in '/'): files, and folders ending in '/'. */
    std::function<std::vector<std::string>(const std::string &folder)> list;
};

class SearchSet;

/**
 * What a script reads of `view` (ContentScriptFiles): a loose file
 * through a reader, so no more than allowed is read, an archive's member
 * read whole, as archives give them.
 */
ContentScriptFiles contentScriptFiles(const std::shared_ptr<const SearchSet> &view);

/**
 * Whether a script may name a file it writes so: kept on the player's
 * disk, Windows' included, so at most 200 bytes, without a character
 * Windows keeps out of names or a control character, and no part ending
 * in '.' or ' '.
 */
bool portableContentScriptName(std::string_view name);

/** A mod's own data for its script, kept with the profile. */
struct ContentScriptData {
    std::map<std::string, std::string> settings; ///< the player's, by option ID
    std::map<std::string, std::string> stored;   ///< the script's (reluva.store)
    bool operator==(const ContentScriptData &) const = default;
};

/** One run of a script. */
struct ContentScriptRun {
    ContentScriptLevel level = ContentScriptLevel::kNone; ///< the player's choice
    ContentScriptLimits limits;
    /**
     * The files it reads, to start the game: then its check() and build()
     * run after its top. Null only shows its settings: its top runs alone.
     */
    const ContentScriptFiles *files = nullptr;
    ContentScriptData data;
};

/** What a run left. */
struct ContentScriptResult {
    std::vector<ContentScriptOption> options;
    /** The files it wrote, by normalized name. */
    std::map<std::string, std::vector<uint8_t>> files;
    /** Its kept data afterwards: `data.stored` changed, settings as given. */
    ContentScriptData data;
    /** check()'s answer, why the game can't start; then build() didn't run. */
    std::string problem;
    std::vector<std::string> log; ///< print and reluva.log
};

/**
 * Run a mod's script (`script`, its header read already) in Lua with
 * only what `run.level` allows, within `run.limits`. Its file is
 * `chunk` in its messages. Fails with the script's error; `out` is then
 * unchanged.
 */
Error runContentScript(std::span<const uint8_t> script, const std::string &chunk, const ContentScriptRun &run,
                       ContentScriptResult &out);

/** Where a mod's data is kept under a profile's save folder. */
std::filesystem::path contentScriptDataPath(const std::filesystem::path &savePath, const std::string &localId);

/**
 * Read a mod's data, at most `limit` bytes of file; none kept is empty.
 * `out` is unchanged on failure.
 */
Error loadContentScriptData(const std::filesystem::path &file, size_t limit, ContentScriptData &out);

/** Keep a mod's data, whole or not at all. */
Error saveContentScriptData(const std::filesystem::path &file, const ContentScriptData &data);

} // namespace reluva
