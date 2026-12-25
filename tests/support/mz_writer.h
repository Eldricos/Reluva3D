// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// DOS programs (MZ) made up for tests, as they are or packed the way
// Microsoft's EXEPACK does it.

#include "common/bytes.h"
#include "common/mz.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace reluva::test {

/** The file of `program`, not packed. */
inline std::vector<uint8_t> buildMz(const MzImage &program) {
    constexpr size_t kPage = 512;
    const size_t header = (0x1c + program.relocations.size() * 4 + 15) / 16 * 16;
    std::vector<uint8_t> file(header);
    const auto set = [&](size_t at, size_t v) { writeLE16(file.data() + at, uint16_t(v)); };
    const size_t size = header + program.memory.size();
    set(0x00, 0x5a4d);
    set(0x02, size % kPage);
    set(0x04, (size + kPage - 1) / kPage);
    set(0x06, program.relocations.size());
    set(0x08, header / 16);
    set(0x0c, 0xffff);
    set(0x0e, program.stack.segment);
    set(0x10, program.stack.offset);
    set(0x14, program.start.offset);
    set(0x16, program.start.segment);
    set(0x18, 0x1c);
    for (size_t i = 0; i < program.relocations.size(); ++i) {
        set(0x1c + i * 4, program.relocations[i] & 0xf);
        set(0x1e + i * 4, program.relocations[i] >> 4);
    }
    file.insert(file.end(), program.memory.begin(), program.memory.end());
    return file;
}

/**
 * The file of `program`, packed. Its memory has to be a whole number of
 * paragraphs, with a run of 8 equal bytes somewhere: what's before the
 * first run stays as it is, as in a file of EXEPACK's.
 */
inline std::vector<uint8_t> packMz(const MzImage &program) {
    constexpr size_t kShortestRun = 8;
    const std::vector<uint8_t> &from = program.memory;
    const auto runAt = [&](size_t at) {
        size_t end = at;
        while (end < from.size() && end - at < 0xffff && from[end] == from[at])
            ++end;
        return end - at;
    };
    const auto add16 = [](std::vector<uint8_t> &to, size_t v) {
        to.push_back(uint8_t(v));
        to.push_back(uint8_t(v >> 8));
    };
    std::vector<uint8_t> packed;
    bool started = false; // there's been a run
    for (size_t at = 0; at < from.size();) {
        size_t length = runAt(at);
        uint8_t command = 0xb0;
        if (length >= kShortestRun) {
            packed.push_back(from[at]);
        } else {
            length = 0;
            while (at + length < from.size() && length < 0xffff && runAt(at + length) < kShortestRun)
                ++length;
            packed.insert(packed.end(), from.begin() + ptrdiff_t(at), from.begin() + ptrdiff_t(at + length));
            command = 0xb2;
        }
        at += length;
        if (!started && command == 0xb2)
            continue;
        add16(packed, length);
        packed.push_back(uint8_t(command | (started ? 0 : 1))); // the lowest is unpacked last
        started = true;
    }
    packed.resize((packed.size() + 15) / 16 * 16, 0xff);

    MzImage out;
    out.start = {uint16_t(packed.size() / 16), 18};
    std::vector<uint8_t> code = {0xf4}; // HLT, where EXEPACK's code would be
    for (const char c : std::string_view("Packed file is corrupt"))
        code.push_back(uint8_t(c));
    for (uint32_t list = 0; list < 16; ++list) {
        const auto inList = [&](uint32_t at) { return at >> 16 == list; };
        add16(code, size_t(std::ranges::count_if(program.relocations, inList)));
        for (const uint32_t at : program.relocations)
            if (inList(at))
                add16(code, at & 0xffff);
    }
    out.memory = std::move(packed);
    for (const size_t v :
         {size_t(program.start.offset), size_t(program.start.segment), size_t(0), 18 + code.size(),
          size_t(program.stack.offset), size_t(program.stack.segment), from.size() / 16, size_t(1), size_t(0x4252)})
        add16(out.memory, v);
    out.memory.insert(out.memory.end(), code.begin(), code.end());
    return buildMz(out);
}

} // namespace reluva::test
