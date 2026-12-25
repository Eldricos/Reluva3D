// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey::kotor {

class GameIni;

/**
 * The game's aliases, which name its folders. `OVERRIDE:` is
 * `.\Override\`; they're set from `swkotor.ini`'s `[Alias]` section or the
 * program's defaults, and paths resolved through them, as
 * `docs/engines/odyssey/games/kotor/formats/resources.md#aliases` says.
 */
class Aliases {
public:
    /** One alias as stored: its name in upper case, its value ending with `\`. */
    struct Alias {
        std::string name;
        std::string value;
    };

    /** An alias the program sets at start-up, with its default on the PC. */
    struct Default {
        std::string_view name;
        std::string_view pc;
    };

    /**
     * The program's aliases and their PC defaults, in its order (0x5e4650).
     * `HD0` is `.\`, `CD0` `d:\`, most `.\<name>` in lower case. MUSIC and
     * CURRENTGAME come twice.
     */
    static std::span<const Default> defaults();

    /** None set: every path resolves to "". */
    Aliases() = default;
    /**
     * Each of defaults() set from the ini's `[Alias]` key of its name, or
     * its default when there's no such key (0x5e4320); a key with an empty
     * value sets nothing, not even the default.
     */
    explicit Aliases(const GameIni &ini);

    /**
     * Stores an alias as the program does (0x5e8800): nothing for an empty
     * value; the name in upper case; `\` added to a value without one at
     * its end; the list kept sorted by name, a name already there kept
     * before the new one.
     */
    void set(std::string_view name, std::string_view value);

    /** Every alias stored, sorted by name. */
    const std::vector<Alias> &list() const { return _aliases; }

    /**
     * The alias a path's `<name>:` picks: the first stored whose name
     * starts with it, case ignored, so `TEMP:` is TEMP and not TEMPCLIENT,
     * and `HD:` is HD0 (0x5e8270).
     * @return nullptr if none does.
     */
    const Alias *find(std::string_view name) const;

    /**
     * `<alias>:<rest>` as the program resolves it (0x5e82d0). That's the
     * alias's value, then the rest, a `\` at its start passed over, then
     * `.` and the type's extension where the type has one. "" if there's no
     * `:`, it's first, or no alias matches. Pass kResourceTypeNone for a
     * folder.
     */
    std::string resolve(std::string_view path, uint16_t type) const;

    /**
     * Where a resolved path lies in the game's folder, found with case
     * ignored. `.\` is the folder itself.
     * @return nullopt if it isn't there, or isn't in the folder: on a
     *         drive (`d:\`), from a drive's root, or reaching out by `..`.
     */
    ///@{
    static std::optional<std::filesystem::path> fileIn(const std::filesystem::path &gameFolder,
                                                       std::string_view resolved);
    static std::optional<std::filesystem::path> folderIn(const std::filesystem::path &gameFolder,
                                                         std::string_view resolved);
    ///@}

private:
    std::vector<Alias> _aliases;
};

} // namespace reluva::odyssey::kotor
