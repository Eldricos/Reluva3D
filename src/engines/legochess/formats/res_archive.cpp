// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The .res archives: docs/engines/legochess/formats/res.md.

#include "engines/legochess/formats/res_archive.h"

#include "common/fs.h"
#include "engines/legochess/formats/fields.h"

#include <fstream>
#include <utility>

namespace reluva::legochess {

namespace {

constexpr uint32_t kNone = 0xffffffff;
constexpr size_t kEntrySize = 20; // then the name and its NUL

} // namespace

Error ResArchive::open(const std::filesystem::path &path) {
    _path = path;
    _entries.clear();
    _byName.clear();
    const std::string name = path.filename().string();
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in)
        return Error::fail("cannot open " + path.string());
    const auto end = uint64_t(in.tellg());
    uint8_t head[4] = {};
    in.seekg(0);
    if (!in.read(reinterpret_cast<char *>(head), 4))
        return Error::fail(name + " is too short for an archive");
    const uint32_t directoryAt = readLE32(head);
    if (directoryAt < 4 || directoryAt >= end)
        return Error::fail(name + "'s directory isn't in the file");
    std::vector<uint8_t> directory(size_t(end - directoryAt));
    in.seekg(directoryAt);
    if (!in.read(reinterpret_cast<char *>(directory.data()), std::streamsize(directory.size())))
        return Error::fail("cannot read " + name + "'s directory");

    // A folder's files come after it, before the next entry beside it, as
    // the files are listed. Each entry is met once in a sound directory.
    Fields fields(directory);
    std::vector<std::pair<uint32_t, std::string>> left = {{0, ""}};
    size_t met = 0;
    while (!left.empty()) {
        auto [at, folder] = std::move(left.back());
        left.pop_back();
        if (++met > directory.size() / (kEntrySize + 1))
            return Error::fail(name + "'s directory goes round in a circle");
        const uint32_t child = fields.u32(at);
        const uint32_t next = fields.u32(size_t(at) + 4);
        const bool isFolder = fields.u32(size_t(at) + 8) != 0;
        Entry entry;
        entry.size = fields.u32(size_t(at) + 12);
        entry.offset = fields.u32(size_t(at) + 16);
        const size_t nameAt = size_t(at) + kEntrySize;
        const std::string leaf = nameAt < directory.size() ? fields.text(nameAt, directory.size() - nameAt) : "";
        if (fields.failed() || leaf.empty() || nameAt + leaf.size() >= directory.size())
            return Error::fail(name + "'s directory is cut short");
        if (leaf.find_first_of("/\\:") != std::string::npos || leaf == "." || leaf == "..")
            return Error::fail(name + " has a file with an unusable name");
        entry.name = folder + leaf;
        if (next != kNone)
            left.emplace_back(next, folder);
        if (isFolder) {
            if (child != kNone)
                left.emplace_back(child, entry.name + "/");
            continue;
        }
        if (entry.offset < 4 || uint64_t(entry.offset) + entry.size > directoryAt)
            return Error::fail(name + "'s " + entry.name + " isn't in the file");
        _byName.emplace(normalizeArchiveName(entry.name), _entries.size());
        _entries.push_back(std::move(entry));
    }
    return {};
}

std::vector<std::string> ResArchive::list() const {
    std::vector<std::string> out;
    out.reserve(_entries.size());
    for (const Entry &entry : _entries)
        out.push_back(entry.name);
    return out;
}

bool ResArchive::has(std::string_view name) const {
    return _byName.contains(normalizeArchiveName(name));
}

Error ResArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    out.clear();
    const auto found = _byName.find(normalizeArchiveName(name));
    if (found == _byName.end())
        return Error::fail(std::string(name) + " isn't in " + _path.filename().string());
    const Entry &entry = _entries[found->second];
    std::ifstream in(_path, std::ios::binary);
    in.seekg(entry.offset);
    out.resize(entry.size);
    if (!in || (entry.size && !in.read(reinterpret_cast<char *>(out.data()), std::streamsize(entry.size)))) {
        out.clear();
        return Error::fail("cannot read " + entry.name + " from " + _path.filename().string());
    }
    return {};
}

} // namespace reluva::legochess
