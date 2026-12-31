// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/lithtech/formats/rez_archive.h"

#include <algorithm>
#include <fstream>
#include <string_view>
#include <utility>

namespace reluva::lithtech {

namespace {

constexpr size_t kHeaderSize = 168;
constexpr std::string_view kSignature = "RezMgr Version 1 ";
constexpr size_t kSignatureAt = 2; // after a line end
constexpr uint32_t kFolder = 1;
constexpr size_t kFolderEntrySize = 16; // before its name
constexpr size_t kFileEntrySize = 28;   // before its name
constexpr int kMaxDepth = 32;           // ours, against a folder inside itself

uint32_t le32(const uint8_t *p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

struct Folder {
    std::string prefix; // "" or ending in '/'
    uint32_t position = 0;
    uint32_t size = 0;
    int depth = 0;
};

bool readAt(std::ifstream &in, uint32_t position, std::vector<uint8_t> &out) {
    in.clear();
    in.seekg(std::streamoff(position));
    return out.empty() || static_cast<bool>(in.read(reinterpret_cast<char *>(out.data()), std::streamsize(out.size())));
}

// The text at `at`, moving past its NUL; false if there's none.
bool takeText(const std::vector<uint8_t> &data, size_t &at, std::string &out) {
    const auto start = data.begin() + std::ptrdiff_t(at);
    const auto end = std::find(start, data.end(), uint8_t(0));
    if (end == data.end())
        return false;
    out.assign(start, end);
    at += out.size() + 1;
    return true;
}

} // namespace

Error RezArchive::open(const std::filesystem::path &path) {
    _path = path;
    _entries.clear();
    _byName.clear();
    const std::string where = path.filename().string();
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in)
        return Error::fail("Cannot open " + path.string());
    const uint64_t fileSize = uint64_t(in.tellg());
    std::vector<uint8_t> header(kHeaderSize);
    if (fileSize < kHeaderSize || !readAt(in, 0, header) ||
        !std::equal(kSignature.begin(), kSignature.end(), header.begin() + kSignatureAt) || le32(&header[127]) != 1)
        return Error::fail(where + " isn't a LithTech archive Reluva reads");

    const auto inside = [fileSize](uint32_t position, uint32_t size) { return uint64_t(position) + size <= fileSize; };
    std::vector<Folder> folders = {{"", le32(&header[131]), le32(&header[135]), 0}};
    // No two folders share bytes, so all of them can't come to more than the file.
    uint64_t folderBytes = 0;
    while (!folders.empty()) {
        const Folder folder = std::move(folders.back());
        folders.pop_back();
        folderBytes += folder.size;
        if (!inside(folder.position, folder.size) || folderBytes > fileSize || folder.depth > kMaxDepth)
            return Error::fail(where + ": the folder " + folder.prefix + " is damaged");
        std::vector<uint8_t> data(folder.size);
        if (!readAt(in, folder.position, data))
            return Error::fail("Cannot read " + path.string());
        for (size_t at = 0; at < data.size();) {
            const auto damaged = [&] { return Error::fail(where + ": the folder " + folder.prefix + " is damaged"); };
            if (data.size() - at < kFolderEntrySize)
                return damaged();
            const uint8_t *entry = &data[at];
            const uint32_t kind = le32(entry);
            const uint32_t position = le32(entry + 4);
            const uint32_t size = le32(entry + 8);
            std::string name;
            if (kind == kFolder) {
                at += kFolderEntrySize;
                if (!takeText(data, at, name))
                    return damaged();
                folders.push_back({folder.prefix + name + "/", position, size, folder.depth + 1});
                continue;
            }
            if (kind != 0 || data.size() - at < kFileEntrySize)
                return damaged();
            std::string extension;
            for (int i = 3; i >= 0; --i) // stored in reverse
                if (entry[20 + i])
                    extension += char(entry[20 + i]);
            const uint32_t keys = le32(entry + 24);
            std::string description;
            at += kFileEntrySize;
            if (!takeText(data, at, name) || !takeText(data, at, description) || keys > (data.size() - at) / 4)
                return damaged();
            at += size_t(keys) * 4;
            if (!extension.empty())
                name += "." + extension;
            if (!inside(position, size))
                return Error::fail(where + ": " + folder.prefix + name + " runs past the end of the file");
            if (_byName.try_emplace(normalizeArchiveName(folder.prefix + name), _entries.size()).second)
                _entries.push_back({folder.prefix + name, position, size});
        }
    }
    return Error::success();
}

std::vector<std::string> RezArchive::list() const {
    std::vector<std::string> names;
    names.reserve(_entries.size());
    for (const Entry &e : _entries)
        names.push_back(e.name);
    return names;
}

bool RezArchive::has(std::string_view name) const {
    return _byName.count(normalizeArchiveName(name)) != 0;
}

Error RezArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    const auto it = _byName.find(normalizeArchiveName(name));
    if (it == _byName.end())
        return Error::fail(std::string(name) + " not found in " + _path.string());
    const Entry &e = _entries[it->second];
    // Opened per read, so one archive can be read from several threads.
    std::ifstream in(_path, std::ios::binary);
    out.resize(e.size);
    if (!in || !readAt(in, e.position, out))
        return Error::fail("Cannot read " + e.name + " in " + _path.string());
    return Error::success();
}

} // namespace reluva::lithtech
