// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Builds small InstallShield .Z archives for tests
// (docs/common/installshield-z.md).

#pragma once

#include "common/bytes.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::test {

/** A file to put in the archive: its path, '/' between folders. */
struct ZEntry {
    std::string path;
    std::vector<uint8_t> data;
};

/** `data` as a PKWARE DCL stream of plain bytes, none of it compressed. */
inline std::vector<uint8_t> packDcl(const std::vector<uint8_t> &data) {
    std::vector<uint8_t> out{0, 4}; // bytes as they are; a 1 KB dictionary
    uint32_t used = 0;              // bits in the last byte
    const auto put = [&](uint32_t bits, int count) {
        for (int i = 0; i < count; ++i, used = (used + 1) % 8) {
            if (used == 0)
                out.push_back(0);
            out.back() |= uint8_t(((bits >> i) & 1) << used);
        }
    };
    for (const uint8_t byte : data)
        put(uint32_t(byte) << 1, 9);
    put(0xff01, 16); // the length that ends the stream
    return out;
}

/** An archive holding `files`. */
inline std::vector<uint8_t> makeInstallShieldZ(const std::vector<ZEntry> &files) {
    std::vector<std::string> folders;
    std::vector<uint8_t> out(0xff);
    std::vector<uint8_t> catalog;
    for (const ZEntry &file : files) {
        const size_t slash = file.path.find_last_of('/');
        std::string folder = slash == std::string::npos ? "" : file.path.substr(0, slash);
        std::replace(folder.begin(), folder.end(), '/', '\\');
        const std::string name = file.path.substr(slash == std::string::npos ? 0 : slash + 1);
        auto found = std::find(folders.begin(), folders.end(), folder);
        if (found == folders.end())
            found = folders.insert(folders.end(), folder);
        const std::vector<uint8_t> packed = packDcl(file.data);
        std::vector<uint8_t> record(30 + name.size());
        writeLE16(&record[1], uint16_t(found - folders.begin()));
        writeLE32(&record[3], uint32_t(file.data.size()));
        writeLE32(&record[7], uint32_t(packed.size()));
        writeLE32(&record[11], uint32_t(out.size()));
        writeLE16(&record[23], uint16_t(record.size()));
        record[29] = uint8_t(name.size());
        std::copy(name.begin(), name.end(), record.begin() + 30);
        catalog.insert(catalog.end(), record.begin(), record.end());
        out.insert(out.end(), packed.begin(), packed.end());
    }
    const auto folderOffset = uint32_t(out.size());
    for (const std::string &folder : folders) {
        std::vector<uint8_t> record(6 + folder.size());
        writeLE16(&record[2], uint16_t(record.size()));
        writeLE16(&record[4], uint16_t(folder.size()));
        std::copy(folder.begin(), folder.end(), record.begin() + 6);
        out.insert(out.end(), record.begin(), record.end());
    }
    const auto fileOffset = uint32_t(out.size());
    out.insert(out.end(), catalog.begin(), catalog.end());
    writeLE32(&out[0], 0x8c655d13);
    writeLE16(&out[0x0c], uint16_t(files.size()));
    writeLE32(&out[0x29], folderOffset);
    writeLE32(&out[0x2d], fileOffset - folderOffset);
    writeLE16(&out[0x31], uint16_t(folders.size()));
    writeLE32(&out[0x33], fileOffset);
    writeLE32(&out[0x37], uint32_t(catalog.size()));
    return out;
}

} // namespace reluva::test
