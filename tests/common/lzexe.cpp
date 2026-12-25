// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DOS programs packed by LZEXE (common/lzexe.h), all made here.
//
//   reluva-tests common.unit.lzexe

#include "common/bytes.h"
#include "common/lzexe.h"
#include "tests/support/lzexe_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

using namespace reluva;

namespace {

using Bytes = std::vector<uint8_t>;

// A program with every kind of item, whose image is worked out alongside.
struct Made {
    DosProgram program;
    Bytes file;
};

Made makeProgram() {
    Made made;
    Bytes &image = made.program.image;
    test::LzexePacker packer;
    const auto literal = [&](uint8_t value) {
        packer.literal(value);
        image.push_back(value);
    };
    const auto copied = [&](int back, int length) {
        for (int i = 0; i < length; ++i)
            image.push_back(image[image.size() - size_t(back)]);
    };
    for (int i = 0; i < 300; ++i)
        literal(uint8_t(i * 7 + i / 256));
    for (int length = 2; length <= 5; ++length) {
        packer.nearCopy(length * 50, length);
        copied(length * 50, length);
    }
    packer.nearCopy(1, 5); // over itself: a run
    copied(1, 5);
    packer.nearCopy(256, 2);
    copied(256, 2);
    packer.segmentMark();
    for (const int length : {3, 9, 10, 256}) {
        packer.farCopy(257, length);
        copied(257, length);
    }
    // A long run, for spans of relocations and the farthest copy there is.
    while (image.size() < 70000) {
        packer.farCopy(1, 256);
        copied(1, 256);
    }
    literal(1);
    literal(2);
    literal(3);
    packer.farCopy(8192, 256);
    copied(8192, 256);

    made.program.entry = {0x12, 0x3456};
    made.program.stack = {0x1200, 0x80};
    made.program.extraParagraphs = 0x234;
    made.program.relocations = {{0, 5}, {1, 4}, {0x20, 4}, {0x101f, 10}};
    const Bytes spans = {5, 15, 0, 0xf0, 0x01, 0, 0, 0, 6, 0, 1, 0};
    made.file = test::makeLzexe(packer.finish(), spans, made.program);
    return made;
}

void testUnpack() {
    const Made made = makeProgram();
    CHECK(isLzexe(made.file));
    DosProgram out;
    CHECK(!unpackLzexe(made.file, out));
    CHECK(out.image == made.program.image);
    CHECK(out.entry.segment == 0x12 && out.entry.offset == 0x3456);
    CHECK(out.stack.segment == 0x1200 && out.stack.offset == 0x80);
    CHECK(out.extraParagraphs == 0x234);
    CHECK(std::equal(out.relocations.begin(), out.relocations.end(), made.program.relocations.begin(),
                     made.program.relocations.end(), [](const DosAddress &a, const DosAddress &b) {
                         return a.segment == b.segment && a.offset == b.offset;
                     }));

    // What follows the program in its file isn't the unpacker's to read.
    Bytes longer = made.file;
    longer.resize(longer.size() + 1000, 0xff);
    DosProgram same;
    CHECK(!unpackLzexe(longer, same));
    CHECK(same.image == out.image && same.extraParagraphs == out.extraParagraphs);
}

void testWrite() {
    const Made made = makeProgram();
    const Bytes file = writeDosProgram(made.program);
    CHECK(!isLzexe(file));
    CHECK(file.size() == 512 + made.program.image.size());
    CHECK(file[0] == 'M' && file[1] == 'Z');
    CHECK(size_t(readLE16(&file[4]) - 1) * 512 + readLE16(&file[2]) == file.size());
    CHECK(readLE16(&file[6]) == 4);
    CHECK(readLE16(&file[8]) == 512 / 16);
    CHECK(readLE16(&file[0x0a]) == 0x234);
    const size_t table = readLE16(&file[0x18]);
    CHECK(readLE16(&file[table + 12]) == 10 && readLE16(&file[table + 14]) == 0x101f);
    CHECK(std::equal(made.program.image.begin(), made.program.image.end(), file.begin() + 512));
}

void testDamaged() {
    const Bytes file = makeProgram().file;
    DosProgram out;
    for (size_t size = 0; size < file.size(); ++size)
        CHECK(unpackLzexe(std::span(file).first(size), out));

    // Any bit changed: refused or not, never read or written outside, nor more than a megabyte made.
    for (size_t at = 0; at < file.size(); ++at)
        for (const int change : {0x01, 0x80, 0xff}) {
            Bytes damaged = file;
            damaged[at] = uint8_t(damaged[at] ^ change);
            if (!unpackLzexe(damaged, out))
                CHECK(out.image.size() <= size_t(1) << 20);
        }

    const auto refused = [](test::LzexePacker &packer, const Bytes &spans) {
        DosProgram program;
        program.image.resize(64);
        program.extraParagraphs = 0x100;
        DosProgram unpacked;
        return bool(unpackLzexe(test::makeLzexe(packer.finish(), spans, program), unpacked));
    };
    const Bytes none = {0, 1, 0};
    test::LzexePacker whole;
    whole.literal(1);
    whole.literal(2);
    CHECK(!refused(whole, none));
    test::LzexePacker before; // from before the program's start
    before.literal(1);
    before.nearCopy(2, 2);
    CHECK(refused(before, none));
    test::LzexePacker more; // than there's room for
    more.literal(1);
    for (int i = 0; i < 64; ++i)
        more.farCopy(1, 256);
    CHECK(refused(more, none));
    test::LzexePacker outside; // a relocation past the end
    outside.literal(1);
    outside.literal(2);
    CHECK(refused(outside, {1, 0, 1, 0}));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.lzexe",
                                        {
                                            {"unpack", [](const std::filesystem::path &) { testUnpack(); }},
                                            {"write", [](const std::filesystem::path &) { testWrite(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                        });
