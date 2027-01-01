// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/ea_car_installer.h"

#include "common/sha256.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <string_view>

namespace reluva {

namespace {

// The installer's header: whether it's a car (else a showcase), the car's
// serial number and how many files; then each file's entry.
constexpr size_t kHeader = 12;
constexpr size_t kEntry = 16;
constexpr size_t kName = 12;
// The most files a table may list, whatever the limits: EA's have three.
constexpr uint32_t kMostFiles = 256;

uint32_t le32(const uint8_t *p) {
    return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
           static_cast<uint32_t>(p[3]) << 24;
}

// The program copies up to 12 letters of it after the car's folder and a
// '\' (0x4014c5), so any other way out of that folder is refused.
std::string entryName(const uint8_t *entry) {
    const auto *letters = reinterpret_cast<const char *>(entry + 4);
    const std::string name(letters, std::find(letters, letters + kName, '\0'));
    const bool plain = !name.empty() && name != "." && name != ".." &&
                       std::all_of(name.begin(), name.end(),
                                   [](char c) { return c > ' ' && c < 0x7f && c != '/' && c != '\\' && c != ':'; });
    return plain ? name : std::string();
}

std::string utf8(const std::filesystem::path &path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

} // namespace

bool isEaCarTable(const uint8_t *table, size_t size, uint64_t fileSize) {
    if (size < kHeader)
        return false;
    const uint32_t count = le32(table + 8);
    if (count == 0 || count > kMostFiles || size < kHeader + count * kEntry)
        return false;
    uint64_t total = kEaCarTable + kHeader + uint64_t(count) * kEntry;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *entry = table + kHeader + i * kEntry;
        if (entryName(entry).empty())
            return false;
        total += le32(entry);
    }
    return total == fileSize;
}

Error EaCarInstaller::open(const std::filesystem::path &path, size_t maxFiles, uint64_t maxFileBytes,
                           uint64_t maxTotalBytes) {
    _path = path;
    _where = utf8(path.filename());
    _files.clear();
    _digests.clear();
    std::error_code ec;
    _fileSize = std::filesystem::file_size(path, ec);
    std::ifstream in(path, std::ios::binary);
    in.seekg(static_cast<std::streamoff>(kEaCarTable));
    std::vector<uint8_t> table(kHeader + kMostFiles * kEntry);
    in.read(reinterpret_cast<char *>(table.data()), static_cast<std::streamsize>(table.size()));
    const auto got = static_cast<size_t>(in.gcount());
    if (ec || !isEaCarTable(table.data(), got, _fileSize))
        return Error::fail("Can't read " + _where + " as an EA car installer");
    if (le32(table.data()) == 0)
        return Error::fail(_where + " adds a showcase to a car already installed, which Reluva can't place");
    _serial = le32(table.data() + 4);
    const uint32_t count = le32(table.data() + 8);
    if (count > maxFiles)
        return Error::fail(_where + " has more than " + std::to_string(maxFiles) + " files");
    uint64_t total = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *entry = table.data() + kHeader + i * kEntry;
        File file{entryName(entry), le32(entry)};
        if (file.size > maxFileBytes)
            return Error::fail(_where + ": " + file.name + " is too large to unpack");
        if (file.size > maxTotalBytes - total)
            return Error::fail(_where + " is too large to unpack");
        total += file.size;
        _files.push_back(std::move(file));
    }
    std::vector<std::string> digests;
    if (Error e = pass(nullptr, digests))
        return e;
    _digests = std::move(digests);
    return Error::success();
}

Error EaCarInstaller::read(const std::function<Error(size_t, std::vector<uint8_t> &)> &each) const {
    std::vector<std::string> digests;
    return pass(&each, digests);
}

Error EaCarInstaller::pass(const std::function<Error(size_t, std::vector<uint8_t> &)> *each,
                           std::vector<std::string> &digests) const {
    std::error_code ec;
    if (std::filesystem::file_size(_path, ec) != _fileSize || ec)
        return Error::fail(_where + " has changed since it was checked");
    std::ifstream in(_path, std::ios::binary);
    // The files follow the table, end to end, in its order (0x401444).
    in.seekg(static_cast<std::streamoff>(kEaCarTable + kHeader + _files.size() * kEntry));
    for (size_t i = 0; i < _files.size(); ++i) {
        std::vector<uint8_t> bytes(static_cast<size_t>(_files[i].size));
        in.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (static_cast<uint64_t>(in.gcount()) != _files[i].size)
            return Error::fail("Can't read " + _files[i].name + " from " + _where);
        Sha256 hash;
        hash.update(bytes.data(), bytes.size());
        digests.push_back(hash.hexDigest());
        if (!each)
            continue;
        if (i >= _digests.size() || digests.back() != _digests[i])
            return Error::fail(_where + " has changed since it was checked");
        if (Error e = (*each)(i, bytes))
            return e;
    }
    return Error::success();
}

} // namespace reluva
