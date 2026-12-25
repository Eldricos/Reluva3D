// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/detection.h"

#include <filesystem>
#include <fstream>
#include <string>

namespace reluva::test {

/** Makes a folder with every file of `gameId` by name, none of them the game's own. */
inline void makePaganitzu(const std::filesystem::path &dir, const std::string &gameId) {
    std::filesystem::create_directories(dir);
    for (const paganitzu::Release &release : paganitzu::releases())
        if (release.variant.gameId == gameId)
            for (const FileSignature &file : release.variant.files)
                std::ofstream(dir / file.name, std::ios::binary) << "made up: " << file.name;
}

} // namespace reluva::test
