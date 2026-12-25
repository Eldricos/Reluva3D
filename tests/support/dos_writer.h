// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Files of the DOS years made up for tests: programs, plain and as EXEPACK
// packs them, and data as the ARC archiver packed it.

#pragma once

#include "common/dos_exe.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

using DosBytes = std::vector<uint8_t>;

/** Appends to `to` a little-endian word, or bytes. */
///@{
inline void addWord(DosBytes &to, size_t value) {
    to.push_back(uint8_t(value));
    to.push_back(uint8_t(value >> 8));
}
inline void addBytes(DosBytes &to, const DosBytes &more) {
    to.insert(to.end(), more.begin(), more.end());
}
///@}

/** The program as a file, its image as it is. */
inline DosBytes writeDosProgram(const DosProgram &program) {
    constexpr size_t kTable = 28;
    const size_t header = (kTable + program.relocations.size() * 4 + 15) / 16;
    const size_t size = header * 16 + program.image.size();
    DosBytes file = {'M', 'Z'};
    for (const size_t word : {size % 512, (size + 511) / 512, program.relocations.size(), header, size_t(0),
                              size_t(0xffff), size_t(program.stack.segment), size_t(program.stack.offset), size_t(0),
                              size_t(program.entry.offset), size_t(program.entry.segment), kTable, size_t(0)})
        addWord(file, word);
    for (const DosProgram::Address &a : program.relocations) {
        addWord(file, a.offset);
        addWord(file, a.segment);
    }
    file.resize(header * 16);
    addBytes(file, program.image);
    return file;
}

/**
 * The program as EXEPACK packs it, its first `unpacked` bytes left as they
 * are. Its image has to be whole paragraphs, and its relocations' segments
 * 0x1000 apart.
 */
inline DosBytes writePackedDosProgram(const DosProgram &program, size_t unpacked) {
    constexpr size_t kLeastRun = 8;
    DosBytes packed(program.image.begin(), program.image.begin() + ptrdiff_t(unpacked));
    bool last = true; // the first one written is the last undone
    const auto command = [&](uint8_t kind, size_t length) {
        addWord(packed, length);
        packed.push_back(uint8_t(kind | (last ? 1 : 0)));
        last = false;
    };
    const auto runAt = [&](size_t at) {
        const auto start = program.image.begin() + ptrdiff_t(at);
        return size_t(std::find_if(start, program.image.end(), [&](uint8_t b) { return b != *start; }) - start);
    };
    for (size_t at = unpacked; at < program.image.size();) {
        const size_t run = std::min<size_t>(runAt(at), 0xffff);
        if (run >= kLeastRun) {
            packed.push_back(program.image[at]);
            command(0xb0, run);
            at += run;
            continue;
        }
        const size_t from = at;
        while (at < program.image.size() && at - from < 0xffff && runAt(at) < kLeastRun)
            at++;
        packed.insert(packed.end(), program.image.begin() + ptrdiff_t(from), program.image.begin() + ptrdiff_t(at));
        command(0xb2, at - from);
    }
    packed.resize((packed.size() + 15) / 16 * 16, 0xff);

    const std::string message = "Packed file is corrupt";
    DosBytes code(40, 0x90); // where the unpacking would be
    code.insert(code.end(), message.begin(), message.end());
    for (size_t list = 0; list < 16; ++list) {
        DosBytes offsets;
        for (const DosProgram::Address &a : program.relocations)
            if (a.segment == list << 12)
                addWord(offsets, a.offset);
        addWord(code, offsets.size() / 2);
        addBytes(code, offsets);
    }
    constexpr size_t kHeader = 16;
    DosProgram outer;
    outer.entry = {uint16_t(packed.size() / 16), uint16_t(kHeader)};
    outer.image = std::move(packed);
    for (const size_t word :
         {size_t(program.entry.offset), size_t(program.entry.segment), size_t(0), kHeader + code.size(),
          size_t(program.stack.offset), size_t(program.stack.segment), program.image.size() / 16})
        addWord(outer.image, word);
    addBytes(outer.image, {'R', 'B'});
    addBytes(outer.image, code);
    return writeDosProgram(outer);
}

/** ARC's runs, which both its methods here start with. */
inline DosBytes writeArcRuns(const DosBytes &data) {
    constexpr uint8_t kMark = 0x90;
    DosBytes out;
    for (size_t at = 0; at < data.size();) {
        size_t run = 1;
        while (run < 255 && at + run < data.size() && data[at + run] == data[at])
            run++;
        out.push_back(data[at]);
        if (data[at] == kMark)
            out.push_back(0);
        if (run > 3)
            addBytes(out, {kMark, uint8_t(run)});
        at += run > 3 ? run : 1;
    }
    return out;
}

/** ARC's method 4, by codes that make no attempt to be short: n ones and a zero, the last all ones. `data` can't be empty. */
inline DosBytes writeSqueezed(const DosBytes &data) {
    const DosBytes runs = writeArcRuns(data);
    constexpr size_t kEnd = 256;
    std::vector<size_t> values(runs.begin(), runs.end());
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
    values.push_back(kEnd);
    DosBytes out;
    const size_t nodes = values.size() - 1;
    addWord(out, nodes);
    for (size_t i = 0; i < nodes; ++i) {
        addWord(out, size_t(0) - values[i] - 1);
        addWord(out, i + 1 < nodes ? i + 1 : size_t(0) - values[i + 1] - 1);
    }
    size_t bits = 0;
    const auto add = [&](size_t value) {
        const size_t ones = size_t(std::find(values.begin(), values.end(), value) - values.begin());
        for (size_t i = 0; i < std::min(ones + 1, nodes); ++i, ++bits) {
            if (bits % 8 == 0)
                out.push_back(0);
            out.back() |= uint8_t((i < ones ? 1 : 0) << bits % 8);
        }
    };
    for (const uint8_t byte : runs)
        add(byte);
    add(kEnd);
    return out;
}

/** ARC's method 8. @param clearAfter Starts the table again after that many codes; 0 for never. */
inline DosBytes writeCrunched(const DosBytes &data, size_t clearAfter = 0) {
    constexpr size_t kClear = 256;
    DosBytes bits;
    size_t length = 9;
    size_t group = 0;
    size_t made = kClear + 1; // as the reader counts them, one behind
    bool first = true;
    const auto write = [&](size_t code) {
        for (size_t i = 0; i < length; ++i)
            bits.push_back(uint8_t(code >> i & 1));
    };
    const auto setLength = [&](size_t to) {
        while ((bits.size() - group) % (length * 8) != 0)
            bits.push_back(0);
        group = bits.size();
        length = to;
    };
    std::map<std::pair<size_t, uint8_t>, size_t> table; // a code and a byte more
    size_t codes = 0;
    size_t code = kClear;
    const auto emit = [&] {
        write(code);
        codes++;
        if (!first && made < 4096 && ++made == size_t(1) << length && length < 12)
            setLength(length + 1);
        first = false;
    };
    for (const uint8_t byte : writeArcRuns(data)) {
        if (code == kClear) {
            code = byte;
            continue;
        }
        if (const auto found = table.find({code, byte}); found != table.end()) {
            code = found->second;
            continue;
        }
        emit();
        if (clearAfter != 0 && codes % clearAfter == 0) {
            write(kClear);
            setLength(9);
            table.clear();
            made = kClear + 1;
            first = true;
        } else if (const size_t next = kClear + 1 + table.size(); next < 4096) {
            table[{code, byte}] = next;
        }
        code = byte;
    }
    if (code != kClear)
        emit();
    DosBytes out = {12};
    for (size_t i = 0; i < bits.size(); ++i) {
        if (i % 8 == 0)
            out.push_back(0);
        out.back() |= uint8_t(bits[i] << i % 8);
    }
    return out;
}

} // namespace reluva::test
