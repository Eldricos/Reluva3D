// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/kotor/game_folder.h"

#include "common/fs.h"
#include "common/text.h"
#include "engines/odyssey/formats/resource_archive.h"
#include "engines/odyssey/formats/resource_type.h"

#include <algorithm>
#include <system_error>

namespace reluva::odyssey::kotor {

void GameFolder::open(const std::filesystem::path &folder) {
    _folder = folder;
    _entries.clear();
    _byKey.clear();
    if (folder.empty())
        return;
    // The program lists `*.*` and passes over folders (0x5e5900, 0x5e5b4d).
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec))
        if (!it->is_directory(ec))
            files.push_back(it->path());
    // Windows lists a folder on NTFS in its own order, which Reluva keeps on
    // every system: of two files of one resref and type, the same one stays.
    std::stable_sort(files.begin(), files.end(), [](const std::filesystem::path &a, const std::filesystem::path &b) {
        return fs::windowsNameLess(a.filename().string(), b.filename().string());
    });
    for (const std::filesystem::path &file : files) {
        Entry entry;
        if (!resourceOf(file.filename().string(), entry.resref, entry.type))
            continue;
        entry.file = file;
        // The first of two stays, as in every table (0x40e7f0).
        if (_byKey.emplace(resourceKey(entry.resref, entry.type), _entries.size()).second)
            _entries.push_back(std::move(entry));
    }
}

std::vector<std::string> GameFolder::list() const {
    std::vector<std::string> names;
    names.reserve(_entries.size());
    for (const Entry &e : _entries)
        names.push_back(resourceName(e.resref, e.type));
    return names;
}

bool GameFolder::has(std::string_view name) const {
    std::string resref;
    uint16_t type = 0;
    return parseResourceName(name, resref, type) && find(resref, type) != nullptr;
}

Error GameFolder::read(std::string_view name, std::vector<uint8_t> &out) const {
    std::string resref;
    uint16_t type = 0;
    const Entry *e = parseResourceName(name, resref, type) ? find(resref, type) : nullptr;
    if (!e)
        return Error::fail(std::string(name) + " is not in " + describe());
    return read(*e, out);
}

const GameFolder::Entry *GameFolder::find(std::string_view resref, uint16_t type) const {
    auto it = _byKey.find(resourceKey(resref, type));
    return it == _byKey.end() ? nullptr : &_entries[it->second];
}

Error GameFolder::read(const Entry &entry, std::vector<uint8_t> &out) const {
    uint64_t size = 0;
    if (Error err = fileSize(entry.file, size))
        return err;
    return readFileRange(entry.file, 0, size_t(size), out);
}

bool GameFolder::resourceOf(std::string_view fileName, std::string &resref, uint16_t &type) {
    const size_t dot = fileName.find('.');
    if (dot == std::string_view::npos || dot == 0)
        return false;
    // Only the table's extensions: unlike resourceTypeOf(), digits don't
    // name a number.
    const std::string_view extension = fileName.substr(dot + 1, 3);
    type = kResourceTypeNone;
    for (const ResourceType &t : resourceTypes()) {
        if (text::equalsIgnoreCase(t.extension, extension)) {
            type = t.number;
            break;
        }
    }
    if (type == kResourceTypeNone)
        return false;
    resref = fs::toLower(fileName.substr(0, std::min(dot, kResRefSize)));
    return true;
}

} // namespace reluva::odyssey::kotor
