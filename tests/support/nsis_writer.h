// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/bytes.h"
#include "common/zip.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::test {

/** One step of an installer made with NSIS 2: what it does, with which text, and a file's bytes. */
struct NSISStep {
    enum Kind : uint32_t {
        kEnter,      ///< Goes to a folder.
        kMakeFolder, ///< Makes one without going there.
        kSave,       ///< Keeps a folder's name for later.
        kFile,       ///< Unpacks a file, of these bytes.
        kPackedFile, ///< The same, the bytes being LZMA's.
    };
    Kind kind = kFile;
    std::string text;
    std::vector<uint8_t> data;
};

/** One of NSIS 2's variables in a step's text. */
inline std::string nsisVariable(unsigned number) {
    return {char(0xfd), char(0x80 | (number & 0x7f)), char(0x80 | number >> 7)};
}

/** Builds an installer that takes `steps`, its header as it is, not packed. */
inline std::vector<uint8_t> makeNSIS(const std::vector<NSISStep> &steps, bool checksum = true) {
    const auto u32 = [](std::vector<uint8_t> &v, uint32_t n) {
        for (int shift = 0; shift < 32; shift += 8)
            v.push_back(uint8_t(n >> shift));
    };
    constexpr uint32_t kStepsStart = 300;
    std::vector<uint8_t> list;
    std::string texts("\0Name\0", 6);
    std::vector<uint8_t> files;
    for (const NSISStep &step : steps) {
        const auto text = uint32_t(texts.size());
        texts += step.text + '\0';
        uint32_t fields[7] = {};
        switch (step.kind) {
        case NSISStep::kEnter:
        case NSISStep::kMakeFolder:
            fields[0] = 11;
            fields[1] = text;
            fields[2] = step.kind == NSISStep::kEnter;
            break;
        case NSISStep::kSave:
            fields[0] = 25;
            fields[1] = 31;
            fields[2] = text;
            break;
        case NSISStep::kFile:
        case NSISStep::kPackedFile:
            fields[0] = 20;
            fields[2] = text;
            fields[3] = uint32_t(files.size());
            u32(files, uint32_t(step.data.size()) | (step.kind == NSISStep::kPackedFile ? 0x80000000 : 0));
            files.insert(files.end(), step.data.begin(), step.data.end());
            break;
        }
        for (const uint32_t field : fields)
            u32(list, field);
    }

    std::vector<uint8_t> header(kStepsStart);
    const auto textsStart = uint32_t(kStepsStart + list.size());
    writeLE32(&header[4 + 2 * 8], kStepsStart);
    writeLE32(&header[4 + 2 * 8 + 4], uint32_t(steps.size()));
    writeLE32(&header[4 + 3 * 8], textsStart);
    writeLE32(&header[4 + 4 * 8], uint32_t(textsStart + texts.size()));
    header.insert(header.end(), list.begin(), list.end());
    header.insert(header.end(), texts.begin(), texts.end());

    std::vector<uint8_t> out(1024);
    out[0] = 'M';
    out[1] = 'Z';
    u32(out, checksum ? 0 : 4);
    u32(out, 0xdeadbeef);
    for (const char c : std::string("NullsoftInst"))
        out.push_back(uint8_t(c));
    u32(out, uint32_t(header.size()));
    u32(out, uint32_t(28 + 4 + header.size() + files.size() + (checksum ? 4 : 0)));
    u32(out, uint32_t(header.size()));
    out.insert(out.end(), header.begin(), header.end());
    out.insert(out.end(), files.begin(), files.end());
    if (checksum)
        u32(out, crc32(&out[512], out.size() - 512));
    return out;
}

} // namespace reluva::test
