// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/play_files.h"

#include <filesystem>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>

namespace reluva::nfs {

/** One kind of the files fair play checks, digested in the order of their names. */
class PlayFileGroup {
public:
    explicit PlayFileGroup(std::string what) : _what(std::move(what)) {}

    /** Adds a file, under the name the digest knows it by. */
    void add(const std::string &name, const std::filesystem::path &file);
    /** Adds those of the files `names` in `root` that are there. */
    void addNamed(const std::filesystem::path &root, std::initializer_list<const char *> names);
    /** Adds the files `decidesPlay` (given a name in lower case) picks, in `folder` of `root` and the folders in it. */
    void addFolder(const std::filesystem::path &root, const std::string &folder,
                   const std::function<bool(const std::string &name)> &decidesPlay);

    PlayFiles digest() const;

private:
    std::string _what;
    std::map<std::string, std::filesystem::path> _files;
};

/**
 * install.win, the list of the folders the game reads its files from, but
 * for its language, the CD drive's letter, and where its sounds and movies
 * are.
 */
PlayFiles folderList(const std::filesystem::path &install);

} // namespace reluva::nfs
