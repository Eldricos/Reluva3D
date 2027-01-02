// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/drives.h"

#include "common/text.h"

#include <algorithm>
#include <system_error>

namespace reluva::dos {

namespace {

namespace stdfs = std::filesystem;

// A whole DOS path's names after its drive ("C:\\GAME\\A.DAT": GAME, A.DAT).
std::vector<std::string> components(const std::string &path) {
    std::vector<std::string> parts;
    for (size_t at = 3; at < path.size();) {
        const size_t end = std::min(path.find('\\', at), path.size());
        if (end > at)
            parts.push_back(path.substr(at, end - at));
        at = end + 1;
    }
    return parts;
}

// A host path under `root` for DOS's `parts`, each matched without case, as
// DOS's names are; the parts not there yet are kept as they're asked.
stdfs::path resolve(const stdfs::path &root, const std::vector<std::string> &parts) {
    stdfs::path at = root;
    for (const std::string &part : parts) {
        stdfs::path next = at / part;
        std::error_code e;
        if (!stdfs::exists(next, e) && stdfs::is_directory(at, e))
            for (const stdfs::directory_entry &entry : stdfs::directory_iterator(at, e))
                if (text::toUpper(entry.path().filename().string()) == part) {
                    next = entry.path();
                    break;
                }
        at = next;
    }
    return at;
}

} // namespace

std::optional<stdfs::path> Drives::map(const std::string &path, bool forWriting) const {
    if (path.size() < 3 || path[1] != ':' || !folders.contains(path[0]))
        return std::nullopt;
    const std::vector<std::string> parts = components(path);
    const stdfs::path own = resolve(folders.at(path[0]), parts);
    if (const auto disc = discs.find(path[0]); disc != discs.end())
        disc->second->fetch(own);
    if (writes.empty())
        return own;
    // What the program writes is kept apart, a file copied there before
    // it's first changed, so the game's own files stay as they were.
    const stdfs::path kept = resolve(writes / std::string(1, path[0]), parts);
    std::error_code e;
    if (stdfs::exists(kept, e))
        return kept;
    if (!forWriting)
        return own;
    stdfs::create_directories(kept.parent_path(), e);
    if (stdfs::is_regular_file(own, e))
        stdfs::copy_file(own, kept, e);
    return kept;
}

// The program's writes to a folder, first, so that a file it changed is
// listed as it is now, then the drive's own: both, not map()'s one, which
// once the program has written to the folder is the writes' alone.
std::vector<stdfs::path> Drives::listed(const std::string &path) const {
    std::vector<stdfs::path> out;
    if (path.size() < 3 || path[1] != ':' || !folders.contains(path[0]))
        return out;
    const std::vector<std::string> parts = components(path);
    const stdfs::path own = resolve(folders.at(path[0]), parts);
    if (!writes.empty()) {
        const stdfs::path kept = resolve(writes / std::string(1, path[0]), parts);
        std::error_code e;
        if (stdfs::is_directory(kept, e) && kept != own)
            out.push_back(kept);
    }
    out.push_back(own);
    return out;
}

void Drives::serve(Files &files) const {
    files.mapPath = [this](const std::string &path, bool forWriting) { return map(path, forWriting); };
    files.listedFolders = [this](const std::string &path) { return listed(path); };
}

} // namespace reluva::dos
