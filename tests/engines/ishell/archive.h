// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "tests/support/big_endian_writer.h"

#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace reluva::ishell::test {

/** Writes a folder's archive of documents: their names (in capitals) and texts. */
inline void writeArchive(const std::filesystem::path &folder, const std::map<std::string, std::string> &documents) {
    constexpr uint32_t kDirectorySize = 0x0c + 2 * 18;
    const uint32_t count = uint32_t(documents.size());
    reluva::test::BigEndianWriter index;
    index.zeros(10).u16(2);
    index.u16(7).u32(kDirectorySize).u32(count * 25).u32(count).u32(21);
    index.u16(9).u32(kDirectorySize + count * 25).u32(count * 11).u32(0).u32(0);
    int record = 1;
    for (const auto &[name, text] : documents) {
        const std::string path = "ONTENT/" + name;
        index.add({path.begin(), path.end()}).zeros(21 - path.size()).u16(uint16_t(record++)).u16(1);
    }
    std::string data;
    record = 1;
    for (const auto &[name, text] : documents) {
        index.u16(uint16_t(record++)).u32(uint32_t(data.size())).u32(uint32_t(text.size())).u8(0);
        data += text;
    }
    std::filesystem::create_directories(folder);
    std::ofstream(folder / "MEDIADB.IN1", std::ios::binary)
        .write(reinterpret_cast<const char *>(index.data.data()), std::streamsize(index.data.size()));
    std::ofstream(folder / "MEDIADB.DBB", std::ios::binary) << data;
}

} // namespace reluva::ishell::test
