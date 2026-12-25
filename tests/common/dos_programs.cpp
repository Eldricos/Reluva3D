// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DOS programs (MZ), as they are and packed by EXEPACK. All made here.
//
//   reluva-tests common.unit.dos_programs

#include "common/bytes.h"
#include "common/mz.h"
#include "tests/support/mz_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <vector>

using namespace reluva;

namespace {

// Over 64 KB, for two lists of relocations, with runs and stretches of all
// lengths up to the longest a block can be.
MzImage program() {
    MzImage p;
    p.memory.resize(0x12340);
    uint32_t v = 1;
    for (size_t at = 0; at < 0x4000; ++at) {
        v = v * 69069 + 1;
        // Runs of 1 to 64 bytes.
        const size_t run = v >> 26;
        for (const uint8_t byte = uint8_t(v >> 16); at < 0x4000 && size_t(at % 64) < run; ++at)
            p.memory[at] = byte;
        p.memory[at] = uint8_t(v >> 8);
    }
    p.memory.back() = 0xff; // like the padding, but packed
    p.relocations = {0x21, 0x3fe, 0x1000e, 0x12000};
    p.start = {0x100, 0x20};
    p.stack = {0x1200, 0x340};
    return p;
}

bool same(const MzImage &a, const MzImage &b) {
    return a.memory == b.memory && a.relocations == b.relocations && a.start.segment == b.start.segment &&
           a.start.offset == b.start.offset && a.stack.segment == b.stack.segment && a.stack.offset == b.stack.offset;
}

void testPlain() {
    const MzImage p = program();
    std::vector<uint8_t> file = test::buildMz(p);
    MzImage read;
    CHECK(!parseMz(file, read) && same(p, read) && !read.packed);
    // What follows the program, as its header says, isn't it.
    file.resize(file.size() + 100, 1);
    CHECK(!parseMz(file, read) && same(p, read));
    // One that starts at its first byte, as 0x100 of a segment below it.
    writeLE16(file.data() + 0x14, 0x100);
    writeLE16(file.data() + 0x16, 0xfff0);
    CHECK(!parseMz(file, read) && read.start.position() == 0);
}

void testPacked() {
    MzImage p = program();
    const std::vector<uint8_t> file = test::packMz(p);
    CHECK(file.size() < 0x9000);
    MzImage read;
    CHECK(!parseMz(file, read) && same(p, read) && read.packed);
    // One that isn't packed below its first run.
    p.memory.assign(64, 7);
    for (uint8_t i = 0; i < 40; ++i)
        p.memory[i] = i;
    p.relocations.clear();
    p.start = {1, 2};
    CHECK(!parseMz(test::packMz(p), read) && same(p, read));
}

void testDamaged() {
    MzImage read;
    CHECK(parseMz({}, read) && parseMz(std::vector<uint8_t>(64), read));
    const MzImage p = program();
    for (const std::vector<uint8_t> &file : {test::buildMz(p), test::packMz(p)}) {
        for (size_t size = 0; size < file.size(); size += size < 0x40 ? 1 : 97)
            CHECK(parseMz({file.begin(), file.begin() + ptrdiff_t(size)}, read) && read.memory.empty());
        // Any byte changed gives a program or an error, never a read outside the file.
        for (size_t at = 0; at < file.size(); at += at < 0x40 || at + 0x100 > file.size() ? 1 : 61) {
            std::vector<uint8_t> bad = file;
            bad[at] ^= 0xff;
            (void)parseMz(bad, read);
        }
    }

    // A small one, packed, to damage at a known place.
    MzImage small;
    small.memory.assign(48, 5);
    small.start = {0, 0};
    const std::vector<uint8_t> file = test::packMz(small);
    CHECK(!parseMz(file, read) && read.memory == small.memory);
    // The file: a header of 32 bytes, a paragraph of packed data (5, its
    // length, the command, padding), and EXEPACK's header.
    const auto fails = [&](size_t at, uint8_t value) {
        std::vector<uint8_t> bad = file;
        CHECK(bad[at] != value);
        bad[at] = value;
        return bool(parseMz(bad, read));
    };
    CHECK(file[32] == 5 && file[33] == 48 && file[35] == 0xb1);
    CHECK(fails(33, 49));       // more than the program has room for
    CHECK(fails(35, 0xb0));     // not the last, with nothing before it
    CHECK(fails(35, 0xb3));     // a copy of more than there is
    CHECK(fails(35, 0xa1));     // no such command
    CHECK(fails(48 + 12, 0));   // no room for what's packed
    CHECK(fails(48 + 14, 0));   // the header isn't where the data ends
    CHECK(fails(48 + 14, 3));   // before the start
    CHECK(fails(48 + 19, 'p')); // the message's first letter: no relocations found
    // A header of another size: some other version's.
    std::vector<uint8_t> other = file;
    other[0x14] = 16;
    writeLE16(other.data() + 48 + 14, 0x4252);
    CHECK(parseMz(other, read));
    // One whose header would be below it.
    other = file;
    writeLE16(other.data() + 0x16, 0xffff);
    writeLE16(other.data() + 32, 0x4252);
    CHECK(parseMz(other, read));
}

} // namespace

static const test::Suite kSuite("common.unit.dos_programs",
                                {{"plain", [](const std::filesystem::path &) { testPlain(); }},
                                 {"packed", [](const std::filesystem::path &) { testPacked(); }},
                                 {"damaged", [](const std::filesystem::path &) { testDamaged(); }}});
