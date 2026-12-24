// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::stacademy {

/**
 * Every file of a game: those in `data.dat` and `music.dat`, and those in
 * its folder, the CDs' films and voices among them.
 */
class GameFiles {
public:
    /** Opens the game in `folder`. Fails without its `data.dat`. */
    Error open(const std::filesystem::path &folder);

    /** A file's contents, by its whole name with '/' between folders, in any case. */
    ///@{
    bool has(std::string_view name) const { return _files.has(name); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const { return _files.read(name, out); }
    ///@}
    /** Every name, sorted. */
    const std::vector<std::string> &names() const { return _names; }
    /** The names that end in one of `extensions` (".acm"), in any case. */
    std::vector<std::string> namesOf(const std::vector<std::string> &extensions) const;

private:
    SearchSet _files;
    std::vector<std::string> _names;
};

/** Whether a file is a film: `.MVE`, or `.002` and so on for another ending of one. */
bool isFilmName(std::string_view name);

} // namespace reluva::stacademy
