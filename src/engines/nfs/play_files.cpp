// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/play_files.h"

#include "common/fs.h"
#include "common/md5.h"

#include <algorithm>
#include <fstream>

namespace reluva::nfs {

void PlayFileGroup::add(const std::string &name, const std::filesystem::path &file) {
    _files[fs::toLower(name)] = file;
}

void PlayFileGroup::addNamed(const std::filesystem::path &root, std::initializer_list<const char *> names) {
    for (const char *name : names)
        if (const auto file = fs::findFile(root, name))
            add(name, *file);
}

void PlayFileGroup::addFolder(const std::filesystem::path &root, const std::string &folder,
                              const std::function<bool(const std::string &name)> &decidesPlay) {
    const auto found = fs::findDirectory(root, folder);
    if (!found)
        return;
    std::error_code ec;
    for (std::filesystem::recursive_directory_iterator it(*found, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(ec) && decidesPlay(fs::toLower(it->path().filename().string())))
            add(folder + "/" + it->path().lexically_relative(*found).generic_string(), it->path());
}

PlayFiles PlayFileGroup::digest() const {
    Md5 md5;
    for (const auto &[name, file] : _files) {
        // One that can't be read has no digest, and is no release's.
        const std::string line = name + " " + fs::md5File(file, 0).value_or("") + "\n";
        md5.update(line.data(), line.size());
    }
    return {_what, _files.size(), md5.hexDigest()};
}

PlayFiles folderList(const std::filesystem::path &install) {
    constexpr int kLanguageLines = 2;
    PlayFiles list{"list of folders", 0, ""};
    Md5 md5;
    if (const auto file = fs::findFile(install, "install.win")) {
        list.count = 1;
        std::ifstream in(*file, std::ios::binary);
        std::string line;
        for (int n = 0; std::getline(in, line); ++n) {
            if (n < kLanguageLines)
                continue;
            line = fs::toLower(line);
            line.erase(std::find_if(line.begin(), line.end(), [](char c) { return c == '\r' || c == '\0'; }),
                       line.end());
            if (line.find("\\audio\\") != std::string::npos || line.find("\\movies\\") != std::string::npos)
                line.erase(0, line.find('\\'));
            else if (const size_t drive = line.find(":\\"); drive != std::string::npos && drive > 0)
                line.erase(drive - 1, 1);
            md5.update(line.data(), line.size());
            md5.update("\n", 1);
        }
    }
    list.digest = md5.hexDigest();
    return list;
}

} // namespace reluva::nfs
