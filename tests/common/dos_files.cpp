// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DOS programs, EXEPACK's packing undone, and ARC's methods. All the files
// are made here.
//
//   reluva-tests common.unit.dos_files

#include "common/arc.h"
#include "common/bytes.h"
#include "common/dos_exe.h"
#include "tests/support/damage.h"
#include "tests/support/dos_writer.h"
#include "tests/support/test.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <random>
#include <span>
#include <string>

using namespace reluva;

namespace {

using Bytes = test::DosBytes;

// Runs and bytes with none, over 64 KB.
DosProgram someProgram() {
    DosProgram program;
    std::mt19937 random(7);
    while (program.image.size() < 0x12000) {
        program.image.insert(program.image.end(), random() % 40 + 1, uint8_t(random()));
        for (uint32_t n = random() % 60; n > 0; --n)
            program.image.push_back(uint8_t(random()));
    }
    program.image.resize(0x12000);
    program.relocations = {{0, 0x10}, {0, 0xfff0}, {0x1000, 0x1ffe}};
    program.entry = {0x20, 0x123};
    program.stack = {0x1100, 0x800};
    return program;
}

bool same(const DosProgram &a, const DosProgram &b) {
    return a.image == b.image && a.relocations == b.relocations && a.entry == b.entry && a.stack == b.stack;
}

void testPrograms() {
    const DosProgram program = someProgram();
    DosProgram read;
    Bytes plain = test::writeDosProgram(program);
    CHECK(!readDosProgram(plain, read) && !read.packed && same(read, program));
    // What follows a program, its own data or another's, isn't part of it.
    Bytes followed = plain;
    test::addBytes(followed, {1, 2, 3});
    CHECK(!readDosProgram(followed, read) && same(read, program));
    CHECK(read.entry.place() == 0x323);

    CHECK(readDosProgram(std::span(plain).first(plain.size() - 1), read).message == "the program is cut short");
    CHECK(readDosProgram(std::span(plain).first(27), read).message == "not a DOS program");
    CHECK(readDosProgram(Bytes(100, 'M'), read).message == "not a DOS program");
    // A relocation past the end, and an entry there.
    DosProgram wrong = program;
    wrong.relocations.push_back({0x1000, 0x1fff});
    CHECK(readDosProgram(test::writeDosProgram(wrong), read).message == "the program is damaged");
    wrong = program;
    wrong.entry = {0x1200, 0};
    CHECK(readDosProgram(test::writeDosProgram(wrong), read).message == "the program is damaged");
}

void testExepack() {
    const DosProgram program = someProgram();
    DosProgram read;
    for (const size_t left : {size_t(0), size_t(100)}) {
        const Bytes file = test::writePackedDosProgram(program, left);
        CHECK(!readDosProgram(file, read) && read.packed && same(read, program));
    }

    // Without its relocations; with a command there isn't; with one too
    // long; and with the last one not marked.
    const Bytes file = test::writePackedDosProgram(program, 0);
    const auto broken = [&](size_t at, uint8_t byte) {
        Bytes copy = file;
        copy[at] = byte;
        return readDosProgram(copy, read).message == "the program is damaged";
    };
    const std::string message = "Packed file";
    const size_t text = size_t(std::search(file.begin(), file.end(), message.begin(), message.end()) - file.begin());
    CHECK(broken(text, 'p'));
    const size_t packer = 32 + size_t(readLE16(&file[22])) * 16; // after the file's own header
    size_t command = packer - 1;
    while (file[command] == 0xff)
        command--;
    CHECK(file[command] == 0xb0 || file[command] == 0xb2);
    CHECK(broken(command, 0xb4) && broken(command - 1, 0xff) && broken(command, uint8_t(file[command] | 1)));
    test::eachDamaged(file, 300, [&](const Bytes &copy) {
        if (!readDosProgram(copy, read))
            CHECK(read.image.size() <= 0x100000);
    });
}

// Text, runs of every length, the mark itself, and enough that isn't
// packable to fill the table and go on with it full.
Bytes someData() {
    Bytes data;
    for (int i = 0; i < 50; ++i)
        for (const char c : std::string("the car's figures "))
            data.push_back(uint8_t(c));
    for (size_t run = 1; run < 600; run += 7)
        data.insert(data.end(), run, uint8_t(run % 3 == 0 ? 0x90 : run));
    std::mt19937 random(11);
    for (int i = 0; i < 9000; ++i)
        data.push_back(uint8_t(random()));
    return data;
}

void testArc() {
    const Bytes data = someData();
    Bytes out;
    CHECK(!unpackArc(ArcMethod::kSqueezed, test::writeSqueezed(data), data.size(), out) && out == data);
    CHECK(!unpackArc(ArcMethod::kCrunched, test::writeCrunched(data), data.size(), out) && out == data);
    for (const size_t clear : {size_t(1), size_t(5), size_t(700)})
        CHECK(!unpackArc(ArcMethod::kCrunched, test::writeCrunched(data, clear), data.size(), out) && out == data);
    // A code used as it's being made: a, aa, aaa...
    const Bytes repeated = {1, 1, 1, 2, 1, 2, 1, 2, 1, 2, 1, 2};
    CHECK(!unpackArc(ArcMethod::kCrunched, test::writeCrunched(repeated), repeated.size(), out) && out == repeated);
    // The checksum's published check value.
    const std::string digits = "123456789";
    CHECK(arcCrc(Bytes(digits.begin(), digits.end())) == 0xbb3d && arcCrc({}) == 0);
}

void testArcDamaged() {
    const Bytes data = someData();
    Bytes out;
    for (const ArcMethod method : {ArcMethod::kSqueezed, ArcMethod::kCrunched}) {
        const Bytes packed = method == ArcMethod::kSqueezed ? test::writeSqueezed(data) : test::writeCrunched(data);
        const std::span<const uint8_t> whole = packed;
        for (const size_t cut : {size_t(0), size_t(1), size_t(3), packed.size() / 2, packed.size() - 40})
            CHECK(bool(unpackArc(method, whole.first(cut), data.size(), out)));
        // Fewer bytes than there should be; and no more than asked for.
        CHECK(bool(unpackArc(method, packed, data.size() + 1, out)));
        CHECK(!unpackArc(method, packed, 10, out) && out.size() == 10);
        test::eachDamaged(packed, 200, [&](const Bytes &copy) {
            if (!unpackArc(method, copy, data.size(), out))
                CHECK(out.size() == data.size());
        });
    }
    // Code lengths ARC didn't use, a first code that isn't a byte's, and
    // one that isn't made yet.
    CHECK(bool(unpackArc(ArcMethod::kCrunched, Bytes{13, 0, 0}, 1, out)));
    CHECK(bool(unpackArc(ArcMethod::kCrunched, Bytes{12, 1, 1}, 1, out)));
    CHECK(bool(unpackArc(ArcMethod::kCrunched, Bytes{12, 1, 4, 2, 0}, 9, out)));
    CHECK(bool(unpackArc(ArcMethod(3), Bytes{1, 2, 3}, 3, out)));
}

} // namespace

static const test::Suite kSuite("common.unit.dos_files",
                                {{"programs", [](const std::filesystem::path &) { testPrograms(); }},
                                 {"exepack", [](const std::filesystem::path &) { testExepack(); }},
                                 {"arc", [](const std::filesystem::path &) { testArc(); }},
                                 {"arc, damaged", [](const std::filesystem::path &) { testArcDamaged(); }}});
