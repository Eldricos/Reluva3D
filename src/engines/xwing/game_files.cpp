// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/game_files.h"

#include "common/fs.h"
#include "engines/xwing/detection.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <system_error>

namespace reluva::xwing {

namespace {

// Every file under `folder` but those under one of `except`.
std::vector<GameFile> filesUnder(const std::filesystem::path &folder, const std::string &prefix,
                                 const std::vector<std::filesystem::path> &except) {
    std::vector<GameFile> files;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(folder, ec);
         !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
        std::error_code ignored;
        if (std::any_of(except.begin(), except.end(),
                        [&](const auto &e) { return std::filesystem::equivalent(it->path(), e, ignored); }))
            it.disable_recursion_pending();
        else if (it->is_regular_file(ignored))
            files.push_back({it->path(), prefix + it->path().lexically_relative(folder).generic_string()});
    }
    std::stable_sort(files.begin(), files.end(),
                     [](const GameFile &a, const GameFile &b) { return fs::windowsNameLess(a.name, b.name); });
    return files;
}

} // namespace

std::vector<GameFile> findGameFiles(const std::filesystem::path &install,
                                    const std::map<std::string, std::string> &settings) {
    const auto cds = findCds(install, settings);
    std::vector<std::filesystem::path> folders;
    for (const std::filesystem::path &cd : cds)
        if (!cd.empty())
            folders.push_back(cd);
    std::vector<GameFile> files = filesUnder(install, "", folders);
    for (size_t i = 0; i < cds.size(); ++i)
        if (!cds[i].empty())
            std::ranges::move(filesUnder(cds[i], "cd" + std::to_string(i + 1) + "/", {}), std::back_inserter(files));
    return files;
}

std::vector<GameFile> filesEnding(const std::vector<GameFile> &files, std::string_view extension) {
    std::vector<GameFile> out;
    for (const GameFile &f : files)
        if (fs::toLower(f.name).ends_with(extension))
            out.push_back(f);
    return out;
}

} // namespace reluva::xwing
