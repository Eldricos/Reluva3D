// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/formats/rpk.h"

#include "common/bytes.h"
#include "common/stream.h"

#include <cstring>
#include <fstream>
#include <system_error>

namespace reluva::gamepp {

namespace {

// More than any archive's directory takes (the game's larger one has 536
// KB), and than any path is long (the game's longest has 100 characters),
// so a damaged file can't use up the memory or send a path in circles.
constexpr uint64_t kMostDirectory = 16u << 20;
constexpr size_t kMostPath = 512;

struct Folder {
    uint32_t name = 0;
    uint32_t parent = 0;
};

// The directory's tables as they are read, before the paths are made.
struct Directory {
    std::unordered_map<uint32_t, std::string> names;
    std::unordered_map<uint32_t, Folder> folders;

    // The folder's path with a '/' after it, "" for the top; false if a
    // folder on the way there is missing or has no name.
    bool path(uint32_t folder, std::string &out) const {
        out.clear();
        while (folder != kRpkTopFolder) {
            const auto found = folders.find(folder);
            if (found == folders.end())
                return false;
            const auto name = names.find(found->second.name);
            if (name == names.end() || out.size() + name->second.size() >= kMostPath)
                return false;
            out.insert(0, name->second + "/");
            folder = found->second.parent;
        }
        return true;
    }
};

// Whether `count` records of at least `size` bytes are left in `in`.
bool holds(const MemoryReadStream &in, uint32_t count, uint32_t size) {
    return uint64_t(count) * size <= uint64_t(in.size() - in.pos());
}

} // namespace

Error RpkArchive::open(const std::filesystem::path &path) {
    _paths = {path};
    _entries.clear();
    _byName.clear();
    _folders = 0;

    std::ifstream file(path, std::ios::binary);
    std::error_code ec;
    const uint64_t size = std::filesystem::file_size(path, ec);
    if (!file || ec)
        return Error::fail("can't be opened");
    uint8_t header[kRpkHeaderSize];
    if (!file.read(reinterpret_cast<char *>(header), sizeof(header)))
        return Error::fail("too short to be one of the game's archives");
    if (std::memcmp(header, kRpkMark, sizeof(kRpkMark)) != 0)
        return Error::fail("isn't one of the game's archives");

    // The program goes by the header alone when the mark is at the start,
    // and by the end of the file when it isn't (0x543d74). Its archives
    // have both, so an end that's missing is a copy cut short.
    const uint64_t at = uint64_t(kRpkHeaderSize) + readLE32(header + sizeof(kRpkMark));
    uint8_t mark[sizeof(kRpkMark)];
    if (size < at + kRpkTrailerSize || !file.seekg(-std::streamoff(sizeof(mark)), std::ios::end) ||
        !file.read(reinterpret_cast<char *>(mark), sizeof(mark)) || std::memcmp(mark, kRpkMark, sizeof(mark)) != 0)
        return Error::fail("is cut short");
    const uint64_t length = size - at - kRpkTrailerSize;
    if (length > kMostDirectory)
        return Error::fail("its directory is too large to be one");
    std::vector<uint8_t> bytes(static_cast<size_t>(length));
    if (!file.seekg(std::streamoff(at)) ||
        !file.read(reinterpret_cast<char *>(bytes.data()), std::streamsize(bytes.size())))
        return Error::fail("its directory can't be read");

    const Error damaged = Error::fail("its directory is damaged");
    MemoryReadStream in(std::move(bytes));
    Directory directory;
    in.readUint32LE(); // the layout's version, 0, as before each folder and file
    const uint32_t names = in.readUint32LE();
    if (!holds(in, names, 8))
        return damaged;
    for (uint32_t i = 0; i < names; ++i) {
        const uint32_t id = in.readUint32LE();
        const uint32_t characters = in.readUint32LE();
        if (!holds(in, characters, 1))
            return damaged;
        directory.names.emplace(id, in.readFixedString(characters));
    }

    in.skip(16 + kRpkDateSize); // the top folder: no name, no parent
    const uint32_t folders = in.readUint32LE();
    if (!holds(in, folders, kRpkFolderSize))
        return damaged;
    for (uint32_t i = 0; i < folders; ++i) {
        const uint32_t number = in.readUint32LE();
        in.skip(8);
        Folder folder;
        folder.name = in.readUint32LE();
        folder.parent = in.readUint32LE();
        in.skip(kRpkDateSize);
        directory.folders.emplace(number, folder);
    }

    const uint32_t files = in.readUint32LE();
    if (in.err() || uint64_t(files) * kRpkFileSize != uint64_t(in.size() - in.pos()))
        return damaged;
    _entries.reserve(files);
    for (uint32_t i = 0; i < files; ++i) {
        in.skip(8);
        const auto name = directory.names.find(in.readUint32LE());
        Entry entry;
        const bool placed = directory.path(in.readUint32LE(), entry.name);
        in.skip(kRpkDateSize);
        entry.offset = in.readUint32LE();
        entry.size = in.readUint32LE();
        if (!placed || name == directory.names.end() || entry.name.size() + name->second.size() > kMostPath ||
            uint64_t(entry.offset) + entry.size > at) {
            _entries.clear();
            _byName.clear();
            return damaged;
        }
        entry.name += name->second;
        // The first of two with one path is the one the program keeps (0x544867).
        _byName.emplace(normalizeArchiveName(entry.name), _entries.size());
        _entries.push_back(std::move(entry));
    }
    _folders = folders;
    return Error::success();
}

void RpkArchive::putOver(const RpkArchive &other) {
    const auto archive = uint32_t(_paths.size());
    _paths.insert(_paths.end(), other._paths.begin(), other._paths.end());
    for (size_t i = 0; i < other._entries.size(); ++i) {
        Entry entry = other._entries[i];
        const std::string name = normalizeArchiveName(entry.name);
        if (other._byName.at(name) != i)
            continue; // the second of a path
        entry.archive += archive;
        const auto [at, isNew] = _byName.emplace(name, _entries.size());
        if (isNew) {
            _entries.push_back(std::move(entry));
        } else {
            entry.name = _entries[at->second].name;
            _entries[at->second] = std::move(entry);
        }
    }
}

std::vector<std::string> RpkArchive::list() const {
    std::vector<std::string> names;
    names.reserve(_entries.size());
    for (const Entry &e : _entries)
        names.push_back(e.name);
    return names;
}

bool RpkArchive::has(std::string_view name) const {
    return _byName.count(normalizeArchiveName(name)) != 0;
}

Error RpkArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    out.clear();
    const auto it = _byName.find(normalizeArchiveName(name));
    if (it == _byName.end())
        return Error::fail(std::string(name) + " is not in " + describe());
    const Entry &e = _entries[it->second];
    const std::filesystem::path &path = _paths[e.archive];
    std::ifstream in(path, std::ios::binary);
    out.resize(e.size);
    if (!in.seekg(std::streamoff(e.offset)) ||
        !in.read(reinterpret_cast<char *>(out.data()), std::streamsize(out.size()))) {
        out.clear();
        return Error::fail("Can't read " + e.name + " from " + path.string());
    }
    return Error::success();
}

} // namespace reluva::gamepp
