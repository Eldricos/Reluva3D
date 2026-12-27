// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/real_program.h"

#include <algorithm>
#include <cstring>

namespace reluva::dos {

namespace {

uint16_t word(std::span<const uint8_t> f, size_t at) {
    return uint16_t(f[at] | f[at + 1] << 8);
}

constexpr size_t kHeader = 0x1c;
constexpr size_t kComMost = 0xff00; // 64K less the PSP's 100h

} // namespace

// The header's fields as Microsoft's MS-DOS Programmer's Reference has them.
Error readRealProgram(std::span<const uint8_t> file, RealProgram &program) {
    program = {};
    const bool mz = file.size() >= 2 && ((file[0] == 'M' && file[1] == 'Z') || (file[0] == 'Z' && file[1] == 'M'));
    if (!mz) {
        if (file.size() > kComMost)
            return Error::fail("a COM file of more than FF00h bytes");
        program.com = true;
        program.image.assign(file.begin(), file.end());
        return Error::success();
    }
    if (file.size() < kHeader)
        return Error::fail("an MZ header cut short");
    const uint16_t lastPage = word(file, 0x02);
    const uint16_t pages = word(file, 0x04);
    const uint16_t count = word(file, 0x06);
    const uint32_t header = uint32_t(word(file, 0x08)) * 16;
    // The last page's bytes: 0 is a whole page. Some linkers left more there
    // than 512; DOS takes only the low 9 bits *(inferred)*.
    uint32_t size = uint32_t(pages) * 512;
    if (lastPage & 0x1ff)
        size -= 512 - (lastPage & 0x1ff);
    if (size < header || header > file.size())
        return Error::fail("an MZ whose header is longer than its program");
    // A file cut short loads what there is.
    const uint32_t end = std::min<uint32_t>(size, uint32_t(file.size()));
    program.image.assign(file.begin() + header, file.begin() + end);
    program.minimum = word(file, 0x0a);
    program.maximum = word(file, 0x0c);
    program.ss = word(file, 0x0e);
    program.sp = word(file, 0x10);
    program.ip = word(file, 0x14);
    program.cs = word(file, 0x16);
    const size_t table = word(file, 0x18);
    if (table + size_t(count) * 4 > file.size())
        return Error::fail("an MZ's relocations past the file's end");
    for (size_t i = 0; i < count; ++i)
        program.relocations.push_back({word(file, table + i * 4), word(file, table + i * 4 + 2)});
    return Error::success();
}

bool RealProgram::place(std::span<uint8_t> memory, uint16_t segment, uint16_t relocateBy) const {
    const size_t at = size_t(segment) << 4;
    if (at + image.size() > memory.size())
        return false;
    std::memcpy(memory.data() + at, image.data(), image.size());
    for (const Relocation &r : relocations) {
        const size_t word = at + (size_t(r.segment) << 4) + r.offset;
        if (word + 2 > memory.size())
            continue; // a broken table's, past memory: left
        const auto v = uint16_t((memory[word] | memory[word + 1] << 8) + relocateBy);
        memory[word] = uint8_t(v);
        memory[word + 1] = uint8_t(v >> 8);
    }
    return true;
}

} // namespace reluva::dos
