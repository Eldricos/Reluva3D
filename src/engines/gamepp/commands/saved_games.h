// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/engine.h"
#include "engines/gamepp/script/machine.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace reluva::gamepp {

/**
 * The saved games that scripts list, make and ask for
 * (docs/engines/gamepp/systems/saved-games.md). What one holds is for
 * whoever has the game to fill and to read, between two steps.
 */
class SavedGameCommands {
public:
    static constexpr int32_t kSlots = 30; ///< The last is for games that save themselves.

    /** @param folder Where they're kept; made when the first is saved. */
    SavedGameCommands(ScriptMachine &machine, std::filesystem::path folder);

    struct Request {
        int32_t slot = 0;
        std::string name;
    };
    /** What a script has asked for since the last time; once each. */
    ///@{
    std::optional<Request> takeSave() { return std::exchange(_save, std::nullopt); }
    std::optional<int32_t> takeLoad() { return std::exchange(_load, std::nullopt); }
    ///@}

    Error write(const Request &request, const std::vector<uint8_t> &game);
    Error read(int32_t slot, std::vector<uint8_t> &game) const;

    static std::filesystem::path fileOf(const std::filesystem::path &folder, int32_t slot);

private:
    void list();

    std::filesystem::path _folder;
    std::array<std::string, kSlots> _names; ///< Empty for a slot without one.
    std::optional<Request> _save;
    std::optional<int32_t> _load;
};

/** The name a saved game has; nothing if the file isn't one. */
std::optional<std::string> savedGameName(const std::filesystem::path &file);

/** Where they are in the folder a game's saves are in. */
std::filesystem::path savedGamesIn(const std::filesystem::path &saveFolder);
/** Those there are, the newest first; each one's id is its slot. */
std::vector<SavedGameInfo> savedGames(const std::filesystem::path &saveFolder);

} // namespace reluva::gamepp
