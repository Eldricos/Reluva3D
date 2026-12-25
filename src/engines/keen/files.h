// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// One episode's files in a folder, by name.

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace reluva::keen {

/** Reads them, and says which is at fault if something's wrong. */
class EpisodeFiles {
public:
    /** The files in `dir` whose endings are the episode's. */
    EpisodeFiles(const std::filesystem::path &dir, int episode);

    /** Reads a data file by its name without the ending, which is the episode's (.CK1). */
    Error read(const std::string &name, std::vector<uint8_t> &out) const;
    /** Reads the program. */
    Error readProgram(std::vector<uint8_t> &out) const;

    /** What's wrong with one of them, with its name. */
    ///@{
    Error fault(const std::string &name, const Error &err) const;
    Error programFault(const Error &err) const;
    ///@}

private:
    Error readNamed(const std::string &file, std::vector<uint8_t> &out) const;

    std::filesystem::path _dir;
    std::string _ending;
    std::string _program;
};

// What the games write themselves.

/** One of those files: Reluva's own, or else the one beside the game, where the original leaves its. */
std::optional<std::filesystem::path> findWritten(const std::filesystem::path &saves, const std::filesystem::path &dir,
                                                 const std::string &name);
/** Reads it; nothing if there's none. */
std::vector<uint8_t> readWritten(const std::filesystem::path &saves, const std::filesystem::path &dir,
                                 const std::string &name);
/** Writes Reluva's own; false if it can't be. */
bool writeWritten(const std::filesystem::path &saves, const std::string &name, const std::vector<uint8_t> &bytes);

} // namespace reluva::keen
