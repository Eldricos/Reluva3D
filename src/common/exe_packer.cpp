// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/exe_packer.h"

#include "common/bytes.h"

#include <algorithm>
#include <string_view>

namespace reluva {

namespace {

bool contains(std::span<const uint8_t> bytes, std::string_view text) {
    return std::search(bytes.begin(), bytes.end(), text.begin(), text.end()) != bytes.end();
}

} // namespace

size_t mzImageSize(std::span<const uint8_t> program) {
    if (program.size() < 6)
        return program.size();
    const uint16_t lastPage = readLE16(program.data() + 2);
    const uint16_t pages = readLE16(program.data() + 4);
    size_t size = size_t(pages) * 512;
    // A last page's size of 0 means a whole one.
    if (lastPage && size >= 512)
        size -= 512 - std::min<uint16_t>(lastPage, 512);
    return std::min(size, program.size());
}

std::string findExePacker(std::span<const uint8_t> program) {
    if (program.size() >= 0x40 && program[0] == 'M' && program[1] == 'Z') {
        const std::span<const uint8_t> header = program.first(0x40);
        // LZEXE writes its version where the MZ header's reserved words are.
        const std::string_view tag(reinterpret_cast<const char *>(header.data() + 0x1c), 4);
        if (tag == "LZ09" || tag == "LZ91")
            return "LZEXE";
        // PKLITE's copyright follows the header, unless removed with -e.
        if (contains(program.first(std::min<size_t>(program.size(), 0x200)), "PKLITE"))
            return "PKLITE";
        // Microsoft's unpacker's one message, in the packed image.
        if (contains(program.first(mzImageSize(program)), "Packed file is corrupt"))
            return "EXEPACK";
        const uint32_t next = readLE32(header.data() + 0x3c);
        if (next >= 0x40 && next <= program.size() - 2 && program[next] == 'L' && program[next + 1] == 'C')
            return "DOS/32A's LC";
    }
    if (contains(program, "UPX!"))
        return "UPX";
    return {};
}

} // namespace reluva
