// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/installshield_z.h"

#include "common/bytes.h"
#include "common/dcl.h"
#include "common/fs.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <set>
#include <span>

namespace reluva {

namespace {

constexpr uint32_t kSignature = 0x8c655d13;
constexpr size_t kHeaderSize = 0x3b;

// An archive's bytes, from a file of its own or a file on a disc's image.
class Input {
public:
    explicit Input(const std::filesystem::path &file) : _file(file, std::ios::binary | std::ios::ate) {
        const auto size = _file.tellg();
        _size = size < 0 ? 0 : uint64_t(size);
    }
    Input(const IsoTrack &disc, uint32_t sector, uint64_t size) : _sector(sector) {
        if (!_disc.open(disc) && _disc.contains(sector, size))
            _size = size;
    }

    // None if it can't be read.
    uint64_t size() const { return _size; }

    bool read(uint64_t offset, std::span<uint8_t> bytes) {
        if (offset > _size || bytes.size() > _size - offset)
            return false;
        if (!_file.is_open())
            return !_disc.read(_sector, offset, bytes.data(), bytes.size());
        _file.seekg(std::streamoff(offset));
        return bool(_file.read(reinterpret_cast<char *>(bytes.data()), std::streamsize(bytes.size())));
    }

private:
    std::ifstream _file;
    IsoTrackReader _disc;
    uint32_t _sector = 0;
    uint64_t _size = 0;
};

bool safeComponent(std::string_view name) {
    if (name.empty() || name.back() == '.' || name.back() == ' ' || name.find_first_of("<>:\"/\\|?*") != name.npos ||
        std::any_of(name.begin(), name.end(), [](unsigned char ch) { return ch < 32; }))
        return false;
    const auto device = fs::toLower(name.substr(0, name.find('.')));
    return device != "con" && device != "prn" && device != "aux" && device != "nul" &&
           !((device.starts_with("com") || device.starts_with("lpt")) && device.size() == 4 && device.back() >= '0' &&
             device.back() <= '9');
}

bool safeFolder(std::string_view path) {
    if (path.empty())
        return true;
    for (;;) {
        const auto slash = path.find('/');
        if (!safeComponent(path.substr(0, slash)))
            return false;
        if (slash == path.npos)
            return true;
        path.remove_prefix(slash + 1);
    }
}

bool readName(Input &in, uint64_t offset, size_t size, std::string &out) {
    out.resize(size);
    return size == 0 || in.read(offset, {reinterpret_cast<uint8_t *>(out.data()), size});
}

bool readFolders(Input &in, uint64_t at, uint64_t end, std::vector<std::string> &folders) {
    for (auto &name : folders) {
        std::array<uint8_t, 6> entry;
        if (end - at < entry.size() || !in.read(at, entry))
            return false;
        const auto length = readLE16(entry.data() + 2);
        const auto nameSize = readLE16(entry.data() + 4);
        if (length < entry.size() + nameSize || length > end - at || !readName(in, at + entry.size(), nameSize, name))
            return false;
        std::replace(name.begin(), name.end(), '\\', '/');
        if (!safeFolder(name))
            return false;
        at += length;
    }
    return at == end;
}

bool readFiles(Input &in, uint64_t at, uint64_t end, uint64_t dataEnd, const std::vector<std::string> &folders,
               std::vector<InstallShieldZFile> &files) {
    std::set<std::string> names;
    for (auto &file : files) {
        std::array<uint8_t, 30> entry;
        if (end - at < entry.size() || !in.read(at, entry))
            return false;
        const auto folder = readLE16(entry.data() + 1);
        const auto length = readLE16(entry.data() + 23);
        const auto nameSize = entry.back();
        file.size = readLE32(entry.data() + 3);
        file.packedSize = readLE32(entry.data() + 7);
        file.offset = readLE32(entry.data() + 11);
        if (folder >= folders.size() || length < entry.size() + nameSize || length > end - at ||
            file.offset < kHeaderSize || uint64_t(file.offset) + file.packedSize > dataEnd || file.packedSize < 2 ||
            !readName(in, at + entry.size(), nameSize, file.path) || !safeComponent(file.path))
            return false;
        if (!folders[folder].empty())
            file.path = folders[folder] + '/' + file.path;
        file.path = text::windows1252ToUtf8(file.path);
        if (!names.insert(fs::toLower(file.path)).second)
            return false;
        at += length;
    }
    return at == end;
}

Error readCatalog(Input &in, const std::string &name, std::vector<InstallShieldZFile> &out) {
    out.clear();
    std::array<uint8_t, kHeaderSize> header;
    if (!in.read(0, header) || readLE32(header.data()) != kSignature)
        return Error::fail(name + " isn't an InstallShield .Z archive");

    const auto fileCount = readLE16(header.data() + 0x0c);
    const auto folderOffset = readLE32(header.data() + 0x29);
    const auto folderSize = readLE32(header.data() + 0x2d);
    const auto folderCount = readLE16(header.data() + 0x31);
    const auto fileOffset = readLE32(header.data() + 0x33);
    const uint64_t fileEnd = uint64_t(fileOffset) + readLE32(header.data() + 0x37);
    if (folderOffset < kHeaderSize || uint64_t(folderOffset) + folderSize > fileOffset || fileEnd > in.size())
        return Error::fail(name + " has invalid catalog offsets");

    std::vector<std::string> folders(folderCount);
    std::vector<InstallShieldZFile> files(fileCount);
    if (!readFolders(in, folderOffset, uint64_t(folderOffset) + folderSize, folders) ||
        !readFiles(in, fileOffset, fileEnd, folderOffset, folders, files))
        return Error::fail(name + " has an invalid folder or file catalog");
    out = std::move(files);
    return Error::success();
}

Error extractFile(Input &in, const std::string &name, const InstallShieldZFile &file, std::vector<uint8_t> &out) {
    out.clear();
    if (uint64_t(file.offset) + file.packedSize > in.size())
        return Error::fail("Couldn't read " + name);
    std::vector<uint8_t> packed(file.packedSize);
    if (!in.read(file.offset, packed))
        return Error::fail("Couldn't read " + name);

    std::vector<uint8_t> decoded;
    if (!decompressDCL(packed.data(), file.packedSize, decoded, file.size) || decoded.size() != file.size)
        return Error::fail("Invalid compressed data for " + name);
    out = std::move(decoded);
    return Error::success();
}

} // namespace

Error readInstallShieldZ(const std::filesystem::path &archive, std::vector<InstallShieldZFile> &out) {
    Input in(archive);
    return readCatalog(in, archive.filename().string(), out);
}

Error readInstallShieldZ(const IsoTrack &disc, const IsoFile &archive, std::vector<InstallShieldZFile> &out) {
    Input in(disc, archive.sector, archive.size);
    return readCatalog(in, archive.path, out);
}

Error extractInstallShieldZFile(const std::filesystem::path &archive, const InstallShieldZFile &file,
                                std::vector<uint8_t> &out) {
    Input in(archive);
    return extractFile(in, archive.filename().string() + ": " + file.path, file, out);
}

Error extractInstallShieldZFile(const IsoTrack &disc, uint32_t sector, const InstallShieldZFile &file,
                                std::vector<uint8_t> &out) {
    Input in(disc, sector, uint64_t(file.offset) + file.packedSize);
    return extractFile(in, disc.file.filename().string() + ": " + file.path, file, out);
}

} // namespace reluva
