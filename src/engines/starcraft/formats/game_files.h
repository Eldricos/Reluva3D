// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/mpq.h"
#include "common/types.h"

#include <cstdint>
#include <deque>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::starcraft {

/**
 * Whether a file holds data the installer made from the player's CD key,
 * which is theirs: it's never shown, copied or logged.
 */
bool isPlayersOwn(std::string_view name);

/** The game's archives, looked in as the game does (docs/engines/starcraft/formats/files.md). */
class GameFiles {
public:
    /**
     * Opens the installed folder's, and the CD's if `disc`, its INSTALL.EXE,
     * is given, and adds the names of their files that can be worked out.
     * Fails without StarDat.mpq; the patch's and Brood War's needn't be there.
     */
    Error open(const std::filesystem::path &folder, const std::filesystem::path &disc = {});

    /** A file by its name, from the first archive that has it. */
    Error read(const std::string &name, std::vector<uint8_t> &out) const;
    /** The archives, the first looked in first. */
    const std::deque<MpqArchive> &archives() const { return _archives; }

private:
    void addNames(const std::filesystem::path &folder);

    std::deque<MpqArchive> _archives;
};

/** The names of files in a program or a file of the game's: its texts that look like one. */
std::vector<std::string> namesIn(std::span<const uint8_t> data);

/** What's wrong with an installed archive or with a map, for Verify Game Files; "" if each named file reads. */
///@{
std::string archiveFault(const std::filesystem::path &file);
std::string mapFault(const std::filesystem::path &file);
///@}

} // namespace reluva::starcraft
