// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DOS programs, plain and packed by EXEPACK (docs/common/dos-programs.md).
// All made here.
//
//   reluva-tests common.unit.dos_program

#include "common/dos_program.h"
#include "tests/support/test.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using Bytes = std::vector<uint8_t>;

void add(Bytes &to, const Bytes &more) {
    to.insert(to.end(), more.begin(), more.end());
}

void add16(Bytes &to, size_t v) {
    add(to, {uint8_t(v), uint8_t(v >> 8)});
}

// An MZ file of an image, started at `cs`:`ip`, with a relocation at 1:0002
// if it's to have one.
Bytes mzFile(const Bytes &image, size_t cs, size_t ip, bool relocated) {
    constexpr size_t kHeader = 32;
    const size_t size = kHeader + image.size();
    Bytes file = {'M', 'Z'};
    for (const size_t v : {size % 512, (size + 511) / 512, size_t(relocated), kHeader / 16, size_t(0), size_t(0xffff),
                           size_t(9), size_t(0x80), size_t(0), ip, cs, size_t(0x1c), size_t(0)})
        add16(file, v);
    add16(file, relocated ? 2 : 0);
    add16(file, relocated ? 1 : 0);
    add(file, image);
    return file;
}

// What EXEPACK makes: the packed bytes, a gap of whole paragraphs if the
// header is the longer kind, the header, code, message and relocations.
struct Packed {
    Bytes data;
    bool longHeader = false;
    size_t gap = 0;           // in paragraphs
    size_t unpackedSize = 64; // in bytes
    size_t signature = 0x4252;
    Bytes relocations; // of the first two 64 KB; the rest have none
};

Bytes packedFile(const Packed &p) {
    Bytes image = p.data;
    while (image.size() % 16)
        image.push_back(0xff);
    image.resize(image.size() + p.gap * 16);
    const size_t cs = image.size() / 16;
    const std::string message = "Packed file is corrupt";
    const Bytes code(5, 0x90);
    Bytes tables = p.relocations;
    tables.resize(tables.size() + size_t(14) * 2);
    const size_t header = p.longHeader ? 18 : 16;
    for (const size_t v : {size_t(0x12), size_t(1), size_t(0), header + code.size() + message.size() + tables.size(),
                           size_t(0x100), size_t(2), p.unpackedSize / 16})
        add16(image, v);
    if (p.longHeader)
        add16(image, p.gap + 1);
    add16(image, p.signature);
    add(image, code);
    add(image, {message.begin(), message.end()});
    add(image, tables);
    return mzFile(image, cs, header, false);
}

// 5 bytes left as they are, 20 times 0x09, 11 bytes copied, and 28 times 0x07.
Packed example() {
    Packed p;
    p.data = {1, 2, 3, 4, 5};
    add(p.data, {9, 20, 0, 0xb1}); // the last to be unpacked
    add(p.data, {10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 11, 0, 0xb2});
    add(p.data, {7, 28, 0, 0xb0});
    p.relocations = {2, 0, 0x02, 0x00, 0x10, 0x00, 0, 0};
    return p;
}

void testPlain() {
    DosProgram program;
    Bytes image(32, 0xcc);
    CHECK(!readDosProgram(mzFile(image, 1, 4, true), program));
    CHECK(!program.packed && program.image == image);
    CHECK(program.codeSegment == 1 && program.codeOffset == 4);
    CHECK(program.stackSegment == 9 && program.stackOffset == 0x80);
    CHECK(program.relocations == std::vector<uint32_t>{0x12});

    // A last page used to its end is written as 0.
    image.resize(512 - 32);
    CHECK(!readDosProgram(mzFile(image, 0, 0, false), program) && program.image == image);

    // What follows the program, as its symbols may, isn't part of it.
    Bytes longer = mzFile(image, 0, 0, false);
    longer.resize(longer.size() + 100);
    CHECK(!readDosProgram(longer, program) && program.image == image);
}

void testPacked() {
    const Packed p = example();
    Bytes expected = {1, 2, 3, 4, 5};
    expected.resize(25, 9);
    add(expected, {10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20});
    expected.resize(64, 7);
    DosProgram program;
    CHECK(!readDosProgram(packedFile(p), program));
    CHECK(program.packed && program.image == expected);
    CHECK(program.codeSegment == 1 && program.codeOffset == 0x12);
    CHECK(program.stackSegment == 2 && program.stackOffset == 0x100);
    CHECK((program.relocations == std::vector<uint32_t>{0x02, 0x10}));

    // The longer header, with a gap in front of it or without.
    for (const size_t gap : {0, 2}) {
        Packed longer = p;
        longer.longHeader = true;
        longer.gap = gap;
        CHECK(!readDosProgram(packedFile(longer), program) && program.packed && program.image == expected);
        CHECK(program.relocations.size() == 2);
    }

    // Without the signature it's a program like any other.
    Packed other = p;
    other.signature = 0x1234;
    CHECK(!readDosProgram(packedFile(other), program) && !program.packed);
}

void testRefused() {
    DosProgram program;
    CHECK(readDosProgram({}, program));
    CHECK(readDosProgram(Bytes(64, 'M'), program));

    const auto refuses = [&](const Packed &p) { return bool(readDosProgram(packedFile(p), program)); };
    Packed p = example();
    p.data.back() = 0xb5; // no such block
    CHECK(refuses(p));
    p = example();
    p.data[p.data.size() - 3] = 70; // more than the program has
    CHECK(refuses(p));
    p = example();
    p.data[8] = 0xb0; // not the last, and only 5 bytes before it
    CHECK(refuses(p));
    p = example();
    p.relocations[2] = 0x3f; // half past the end
    CHECK(refuses(p));
    p = example();
    p.relocations[0] = 0xff; // more than there are
    CHECK(refuses(p));

    // Cut anywhere it's refused; with any byte changed it's read or refused, never worse.
    const Bytes file = packedFile(example());
    for (size_t size = 0; size < file.size(); ++size)
        CHECK(readDosProgram({file.begin(), file.begin() + ptrdiff_t(size)}, program));
    for (size_t at = 0; at < file.size(); ++at)
        for (const uint8_t change : {0xff, 0x01, 0x80}) {
            Bytes damaged = file;
            damaged[at] ^= change;
            if (readDosProgram(damaged, program))
                continue;
            for (const uint32_t place : program.relocations)
                CHECK(place + 2 <= program.image.size());
        }
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.dos_program",
                                        {
                                            {"plain", [](const std::filesystem::path &) { testPlain(); }},
                                            {"packed", [](const std::filesystem::path &) { testPacked(); }},
                                            {"refused", [](const std::filesystem::path &) { testRefused(); }},
                                        });
