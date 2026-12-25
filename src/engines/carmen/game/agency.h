// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/formats/agents.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::carmen {

/**
 * Acme's agents and its Hall of Fame, and which of them is signed in.
 * They're kept in the player's saves folder, in the original's own files
 * (docs/engines/carmen/formats/saves.md).
 */
class Agency {
public:
    /** @param folder Where the files are; if it's empty, nothing is kept. */
    explicit Agency(std::filesystem::path folder) : _folder(std::move(folder)) {}

    /** Reads the files, if there are any. A damaged one is an error, so that nothing is written over it. */
    Error open();

    /** In order of their names. */
    const std::vector<Agent> &agents() const { return _agents; }
    /** Those who have retired with honour, in the order they did. */
    const std::vector<std::string> &fame() const { return _fame; }
    bool full() const { return _agents.size() >= size_t(kMostAgents); }
    /** The agent of that name, or null. */
    const Agent *find(std::string_view name) const;

    /**
     * Takes on an agent, lets one go, or has the one signed in have solved
     * one more case, and writes the roster. If it can't be written, the
     * error says so to the player; it's done all the same.
     */
    ///@{
    Error hire(const Agent &agent);
    Error dismiss(size_t place);
    Error addCase();
    ///@}

    /** Whose turn it is to play, if anyone has signed in. */
    ///@{
    const std::optional<Agent> &current() const { return _current; }
    void signIn(const Agent &agent) { _current = agent; }
    void signOut() { _current.reset(); }
    ///@}

private:
    Error writeRoster() const;

    std::filesystem::path _folder;
    std::vector<Agent> _agents;
    std::vector<std::string> _fame;
    std::optional<Agent> _current;
};

} // namespace reluva::carmen
