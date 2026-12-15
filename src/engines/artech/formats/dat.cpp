// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/artech/formats/dat.h"

#include "common/bytes.h"
#include "common/zip.h"

#include <array>
#include <cstring>
#include <fstream>

namespace reluva::artech {

namespace {

// The program's LE_DATA_* names, by type (0x485b40).
constexpr std::array kTypeNames{"Unknown",      "BMP",        "DopeTAB",       "UAP",          "Native",
                                "GBMTexture",   "GBMPicture", "GenericBitmap", "Wave",         "String",
                                "UserCreated1", "IndexTable", "Chunky",        "TextureArray", "3DModel",
                                "3DPose",       "HMD",        "MESHX",         "JPEG"};

constexpr char kMagic[] = "Artech";

Error readAt(std::ifstream &in, uint64_t offset, size_t size, std::vector<uint8_t> &out) {
    out.resize(size);
    in.seekg(std::streamoff(offset));
    in.read(reinterpret_cast<char *>(out.data()), std::streamsize(size));
    if (!in || size_t(in.gcount()) != size)
        return Error::fail("the file ends early");
    return Error::success();
}

} // namespace

const char *dataTypeName(uint32_t type) {
    return type < kTypeNames.size() ? kTypeNames[type] : "?";
}

Error parseDatHeader(const std::vector<uint8_t> &data, DatHeader &out) {
    out = {};
    // The program compares 7 bytes, the name's NUL included (0x439c9e).
    if (data.size() < kDatHeaderSize || std::memcmp(data.data(), kMagic, sizeof(kMagic)) != 0)
        return Error::fail("not an Artech data archive");
    const uint16_t major = readLE16(data.data() + 8);
    const uint16_t minor = readLE16(data.data() + 10);
    if (major != 2 || minor != 3) // the only version it opens (0x439cda)
        return Error::fail("archive version " + std::to_string(major) + "." + std::to_string(minor) + ", not 2.3");
    const uint32_t count = readLE32(data.data() + 0x14);
    out.unknown = readLE32(data.data() + 0x18);
    if ((data.size() - kDatHeaderSize) / kDatEntrySize < count)
        return Error::fail("the archive's table is cut short");
    out.entries.resize(count);
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *p = data.data() + kDatHeaderSize + size_t(i) * kDatEntrySize;
        out.entries[i] = {readLE32(p), readLE32(p + 4), readLE32(p + 8), readLE32(p + 12)};
    }
    return Error::success();
}

Error unpackDatEntry(const DatEntry &entry, const uint8_t *packed, size_t packedSize, std::vector<uint8_t> &out) {
    if (Error err = inflateZlib(packed, packedSize, entry.size, out))
        return err;
    if (out.size() != entry.size)
        return Error::fail("the entry unpacks to " + std::to_string(out.size()) + " bytes, not " +
                           std::to_string(entry.size));
    return Error::success();
}

Error DatArchive::open(const std::filesystem::path &path) {
    _path = path;
    _header = {};
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return Error::fail(path.string() + ": couldn't open it");
    std::vector<uint8_t> head;
    if (Error err = readAt(in, 0, kDatHeaderSize, head))
        return Error::fail(path.string() + ": " + err.message);
    // A count no file of this size could hold is refused before reading.
    const uint32_t count = readLE32(head.data() + 0x14);
    std::error_code error;
    const auto fileSize = std::filesystem::file_size(path, error);
    if (error || count > (fileSize - kDatHeaderSize) / kDatEntrySize)
        return Error::fail(path.string() + ": the archive's table is cut short");
    std::vector<uint8_t> table;
    if (Error err = readAt(in, kDatHeaderSize, size_t(count) * kDatEntrySize, table))
        return Error::fail(path.string() + ": " + err.message);
    head.insert(head.end(), table.begin(), table.end());
    if (Error err = parseDatHeader(head, _header))
        return Error::fail(path.string() + ": " + err.message);
    return Error::success();
}

Error DatArchive::read(size_t index, std::vector<uint8_t> &out) const {
    out.clear();
    if (index >= _header.entries.size())
        return Error::fail("no entry " + std::to_string(index));
    const DatEntry &entry = _header.entries[index];
    std::ifstream in(_path, std::ios::binary);
    std::vector<uint8_t> packed;
    if (Error err = in ? readAt(in, entry.offset, entry.packedSize, packed) : Error::fail("couldn't open it"))
        return Error::fail(_path.filename().string() + " entry " + std::to_string(index) + ": " + err.message);
    if (Error err = unpackDatEntry(entry, packed.data(), packed.size(), out))
        return Error::fail(_path.filename().string() + " entry " + std::to_string(index) + ": " + err.message);
    return Error::success();
}

} // namespace reluva::artech
