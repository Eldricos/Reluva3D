// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/formats/agents.h"
#include "engines/jedi/formats/settings.h"

#include <filesystem>

namespace reluva::jedi {

/**
 * The files the game keeps for the player: DARKPILO.CFG and JEDI.CFG. They
 * are read from Reluva's folder for the game, or until they're there from the
 * install, whose own are never written.
 */
class PlayerFiles {
public:
    /** Without `folder` nothing is kept. */
    PlayerFiles(std::filesystem::path install, std::filesystem::path folder)
        : _install(std::move(install)), _folder(std::move(folder)) {}

    /** Reads both. One that isn't anywhere, or is damaged, starts as the original's does. */
    void read();
    /** Writes one of them. */
    ///@{
    Error writeAgents() const;
    Error writeSettings() const;
    ///@}

    /** When the agents' file was last written, in seconds since 1970; 0 if that can't be told. */
    int64_t agentsWritten() const;

    Agents agents;
    GameSettings settings;

private:
    Error write(const char *name, const std::vector<uint8_t> &data) const;

    std::filesystem::path _install;
    std::filesystem::path _folder;
};

} // namespace reluva::jedi
