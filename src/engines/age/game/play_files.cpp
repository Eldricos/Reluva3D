// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/age/game/play_files.h"

#include "common/archive.h"
#include "common/fs.h"
#include "common/md5.h"
#include "engines/age/formats/ar_archive.h"

#include <map>
#include <set>
#include <string>
#include <system_error>

namespace reluva::age {

namespace {

using FilesByName = std::map<std::string, std::filesystem::path>;

PlayFiles digested(const char *what, const FilesByName &files) {
    Md5 md5;
    for (const auto &[name, file] : files) {
        // One that can't be read has no digest, and is no release's.
        const std::string line = name + " " + fs::md5File(file, 0).value_or("") + "\n";
        md5.update(line.data(), line.size());
    }
    return {what, files.size(), md5.hexDigest()};
}

} // namespace

std::vector<PlayFiles> playFiles(const std::filesystem::path &install) {
    FilesByName archives;
    std::set<std::string> folders; // the archives'
    std::set<std::string> names;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(install, ec), end; !ec && it != end; it.increment(ec)) {
        if (fs::toLower(it->path().extension().string()) != ".ar" || !it->is_regular_file(ec))
            continue;
        archives.emplace(fs::toLower(it->path().filename().string()), it->path());
        ArArchive archive;
        if (archive.open(it->path()))
            continue; // not mounted either
        for (const ArArchive::Entry &entry : archive.entries()) {
            const std::string name = fs::toLower(entry.name);
            names.insert(name);
            if (const size_t slash = name.find('/'); slash != std::string::npos)
                folders.insert(name.substr(0, slash));
        }
    }
    // Among the archives' files a new one counts too, as the game looks for
    // whatever cars and cities there are.
    FilesByName loose;
    for (std::filesystem::recursive_directory_iterator it(install, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec))
            continue;
        const std::string name = fs::toLower(it->path().lexically_relative(install).generic_string());
        const size_t slash = name.find('/');
        if (names.count(name) || (slash != std::string::npos && folders.count(name.substr(0, slash))))
            loose.emplace(name, it->path());
    }
    return {digested("archives", archives), digested("folders beside the archives", loose)};
}

const std::vector<PlayRelease> &playReleases() {
    static const std::vector<PlayRelease> kReleases = {
        // No file is loose in it: the digest of none.
        {"English", {"4137e3b9ff1fff2c61718b6aec366c0c", "d41d8cd98f00b204e9800998ecf8427e"}},
    };
    return kReleases;
}

} // namespace reluva::age
