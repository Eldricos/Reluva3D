// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/mod_directory_archive.h"

#include <fstream>
#include <limits>
#include <set>

namespace reluva {

namespace {

bool safeRelative(const std::filesystem::path &path) {
    if (path.empty() || path.has_root_path())
        return false;
    for (const auto &part : path) {
        const auto name = part.generic_string();
        if (name.empty() || name == "." || name == ".." ||
            name.find_first_of("\\:") != std::string::npos)
            return false;
    }
    return true;
}

bool plainPath(const std::filesystem::path &path, bool directory) {
    std::error_code ec;
    std::filesystem::path current = path.root_path();
    for (const auto &part : path.relative_path()) {
        current /= part;
        const auto status = std::filesystem::symlink_status(current, ec);
        if (ec || std::filesystem::is_symlink(status))
            return false;
        if (current == path && !directory) {
            if (!std::filesystem::is_regular_file(status))
                return false;
        } else if (!std::filesystem::is_directory(status)) {
            return false;
        }
    }
    return true;
}

} // namespace

Error ModDirectoryArchive::open(const std::filesystem::path &root) {
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(root, ec);
    if (ec || !std::filesystem::is_directory(status) || std::filesystem::is_symlink(status))
        return Error::fail("Invalid mod directory: " + root.string());
    // Canonicalize the user-selected root, not individual resource paths.
    const auto absolute = std::filesystem::canonical(root, ec);
    if (ec || !plainPath(absolute, true))
        return Error::fail("Cannot resolve mod directory: " + root.string());
    std::map<std::string, std::filesystem::path> files;
    std::set<std::string> names;
    for (std::filesystem::recursive_directory_iterator it(absolute, ec), end; !ec && it != end; it.increment(ec)) {
        const auto entry = it->symlink_status(ec);
        if (ec)
            break;
        const auto relative = it->path().lexically_relative(absolute);
        if (!safeRelative(relative) || std::filesystem::is_symlink(entry) ||
            (!std::filesystem::is_regular_file(entry) && !std::filesystem::is_directory(entry)))
            return Error::fail("Unsafe mod entry: " + it->path().string());
        const auto key = normalizeArchiveName(relative.generic_string());
        if (!names.insert(key).second)
            return Error::fail("Ambiguous mod entry: " + key);
        if (key == "reluva.mod.ini") {
            if (!std::filesystem::is_regular_file(entry))
                return Error::fail("Manifest is not a file");
            continue;
        }
        if (std::filesystem::is_regular_file(entry))
            files.emplace(key, relative);
    }
    if (ec)
        return Error::fail("Cannot index mod directory: " + ec.message());
    _root = absolute;
    _files = std::move(files);
    return Error::success();
}

std::vector<std::string> ModDirectoryArchive::list() const {
    std::vector<std::string> names;
    for (const auto &[key, path] : _files)
        names.push_back(path.generic_string());
    return names;
}

bool ModDirectoryArchive::has(std::string_view name) const {
    return _files.count(normalizeArchiveName(name)) != 0;
}

Error ModDirectoryArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    const auto it = _files.find(normalizeArchiveName(name));
    if (it == _files.end())
        return Error::fail("Missing mod resource: " + std::string(name));
    const auto path = _root / it->second;
    // Recheck every component, including the root, before opening the file.
    if (!plainPath(path, false))
        return Error::fail("Unsafe or missing mod resource: " + path.string());
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in)
        return Error::fail("Cannot open mod resource: " + path.string());
    const std::streamoff size = in.tellg();
    if (size < 0 || static_cast<uintmax_t>(size) > std::vector<uint8_t>().max_size() ||
        size > std::numeric_limits<std::streamsize>::max())
        return Error::fail("Invalid mod resource size");
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    in.seekg(0);
    if (!in || (size && !in.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(size))))
        return Error::fail("Cannot read mod resource: " + path.string());
    out = std::move(bytes);
    return Error::success();
}

} // namespace reluva
