// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Telling DOS programs apart, on programs built here: real mode with and
// without data after it, packed ones, programs bound to DOS extenders, and
// the other formats.
//
//   reluva-tests common.unit.dos_program

#include "common/dos_program.h"
#include "common/le.h"
#include "tests/support/le_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace reluva;
using Bytes = std::vector<uint8_t>;
using Format = DosProgram::Format;

void put(Bytes &b, size_t at, std::string_view text) {
    if (b.size() < at + text.size())
        b.resize(at + text.size());
    std::copy(text.begin(), text.end(), b.begin() + long(at));
}

// A real-mode program DOS loads `size` bytes of (a multiple of 16), with
// `extra` bytes after them.
Bytes realMode(size_t size, size_t extra = 0) {
    Bytes b(size + extra, 0);
    b[0] = 'M';
    b[1] = 'Z';
    b[2] = uint8_t(size % 512);
    b[3] = uint8_t((size % 512) >> 8);
    const size_t pages = (size + 511) / 512;
    b[4] = uint8_t(pages);
    b[5] = uint8_t(pages >> 8);
    b[8] = 4; // a header of 64 bytes
    b[0x18] = 0x1c;
    return b;
}

DosProgram classify(const Bytes &b, std::string_view name = "GAME.EXE") {
    return classifyDosProgram(b, name);
}

void testRealMode() {
    DosProgram p = classify(realMode(0x430));
    CHECK(p.format == Format::kMz && !p.appended && p.extender.empty() && p.packer.empty());
    CHECK(p.describe() == "MZ real mode");
    p = classify(realMode(0x430, 0x1000));
    CHECK(p.format == Format::kMz && p.appended);
    CHECK(p.describe() == "MZ real mode, with data after it");
    // A last page's size of 0 is a whole page.
    Bytes whole = realMode(0x400);
    CHECK(!classify(whole).appended);

    Bytes packed = realMode(0x430);
    put(packed, 0x1c, "LZ91");
    CHECK(classify(packed).describe() == "MZ real mode, packed with LZEXE");
    packed = realMode(0x430);
    put(packed, 0x1e, "PKLITE Copr. 1990-92 PKWARE Inc. All Rights Reserved");
    CHECK(classify(packed).packer == "PKLITE");
    packed = realMode(0x430);
    put(packed, 0x400, "Packed file is corrupt");
    CHECK(classify(packed).packer == "EXEPACK");
    // EXEPACK's message after what DOS loads is someone else's.
    packed = realMode(0x400, 0x100);
    put(packed, 0x420, "Packed file is corrupt");
    CHECK(classify(packed).packer.empty());
    packed = realMode(0x430);
    put(packed, 0x200, "UPX!");
    CHECK(classify(packed).packer == "UPX");
}

void testOtherFormats() {
    Bytes com(100, 0x90);
    CHECK(classify(com, "GAME.COM").format == Format::kCom);
    CHECK(classify(com, "game.com").describe() == "COM");
    CHECK(classify(com, "GAME.DAT").describe() == "not a program");
    CHECK(classify({}, "EMPTY.COM").format == Format::kCom);

    Bytes pe = realMode(0x80, 0x100);
    pe[0x18] = 0x40;
    pe[0x3c] = 0x80;
    put(pe, 0x80, std::string_view("PE\0\0", 4));
    CHECK(classify(pe).describe() == "PE");
    put(pe, 0x50, "WDOSX");
    CHECK(classify(pe).describe() == "PE, WDOSX");
    Bytes ne = realMode(0x80, 0x100);
    ne[0x3c] = 0x80;
    put(ne, 0x80, "NE");
    CHECK(classify(ne).format == Format::kNe);

    Bytes exp(0x200, 0);
    put(exp, 0, "P3");
    CHECK(classify(exp, "GAME.EXP").describe() == "Phar Lap EXP");
    Bytes bound = realMode(0x400);
    put(bound, 0x100, "Phar Lap 386|DOS-Extender");
    bound.resize(0x400);
    put(bound, 0x400, "P3");
    bound.resize(0x600);
    CHECK(classify(bound).describe() == "Phar Lap EXP, Phar Lap");
    Bytes bw = realMode(0x400);
    put(bw, 0x100, "DOS/16M");
    put(bw, 0x400, "BW");
    CHECK(classify(bw).describe() == "BW, Rational DOS/16M");
}

// DJGPP's: a 2048-byte stub with its stub information, then COFF.
void testDjgpp() {
    Bytes go32 = realMode(0x800);
    put(go32, 0x200, "go32stub, v 2.0");
    put(go32, 0x300, "CWSDPMI.EXE");
    go32.resize(0x800 + 0x100);
    go32[0x800] = 0x4c;
    go32[0x801] = 0x01;
    go32[0x800 + 16] = 28;
    go32[0x800 + 20] = 0x0b;
    go32[0x800 + 21] = 0x01;
    DosProgram p = classify(go32);
    CHECK(p.format == Format::kCoff && p.extender == "DJGPP go32");
    CHECK(p.describe() == "COFF, DJGPP go32");
    // COFF alone, the stub taken off.
    const Bytes coff(go32.begin() + 0x800, go32.end());
    CHECK(classify(coff).format == Format::kCoff);
    // Something else after a stub: not COFF without a.out's header.
    go32[0x800 + 20] = 0;
    CHECK(classify(go32).format == Format::kMz);
}

test::TestLe program(std::string_view extender, bool bound) {
    test::TestLe le;
    if (bound) {
        le.extender = realMode(0x400);
        put(le.extender, 0x100, extender);
    }
    test::TestLeObject code;
    code.data.assign(0x100, 0xc3);
    le.objects = {code};
    return le;
}

void testExtended() {
    // Bound, its extender's program first.
    DosProgram p = classify(test::writeLe(program("DOS/4GW Protected Mode Run-time Version 1.97", true)));
    CHECK(p.format == Format::kLe && p.extender == "DOS/4GW");
    CHECK(p.describe() == "LE, DOS/4GW");
    CHECK(classify(test::writeLe(program("DOS/4G", true))).extender == "DOS/4G");
    CHECK(classify(test::writeLe(program("CauseWay DOS Extender", true))).extender == "CauseWay");
    // PMODE/W's and DOS/32A's stubs are the extender, e_lfanew leading on.
    test::TestLe le = program("", false);
    le.extender = realMode(0x400);
    le.extender[0x3c] = 0x00;
    le.extender[0x3d] = 0x04;
    put(le.extender, 0x100, "PMODE/W v1.33 DOS extender - Copyright 1994-1997, Daredevil and Tran.");
    le.stub = false;
    Bytes stubbed = test::writeLe(le);
    p = classify(stubbed);
    CHECK(p.describe() == "LE, PMODE/W");
    LeImage image;
    std::vector<uint8_t> code;
    CHECK(!parseLe(stubbed, image) && image.stub == 0 && image.header == 0x400);
    CHECK(!readLeObject(stubbed, image, 1, code) && code.size() == 0x100 && code[0xff] == 0xc3);
    put(stubbed, 0x100, "DOS/32A ");
    CHECK(classify(stubbed).extender == "DOS/32A");
    // The program's own text isn't looked at.
    le = program("", false);
    put(le.objects[0].data, 0x10, "DOS/4GW");
    CHECK(classify(test::writeLe(le)).describe() == "LE");
    le.lx = true;
    CHECK(classify(test::writeLe(le)).describe() == "LX");
    le.stub = false;
    CHECK(classify(test::writeLe(le)).describe() == "LX");
    // Packed, found all the same.
    le = program("DOS/4GW", true);
    put(le.objects[0].data, 0x20, "UPX!");
    CHECK(classify(test::writeLe(le)).describe() == "LE, DOS/4GW, packed with UPX");
    Bytes lc = realMode(0x80, 0x100);
    lc[0x3c] = 0x80;
    put(lc, 0x80, "LC");
    put(lc, 0x40, "DOS/32A");
    CHECK(classify(lc).describe() == "MZ real mode, with data after it, DOS/32A, packed with DOS/32A's LC");
}

// Cut short at every length, nothing is read past the end.
void testCut() {
    const Bytes file = test::writeLe(program("DOS/4GW", true));
    for (size_t n = 0; n <= file.size(); ++n)
        (void)classify(Bytes(file.begin(), file.begin() + long(n))).describe();
    Bytes go32 = realMode(0x800, 0x40);
    go32[0x800] = 0x4c;
    go32[0x801] = 0x01;
    for (size_t n = 0; n <= go32.size(); ++n)
        (void)classify(Bytes(go32.begin(), go32.begin() + long(n)));
    CHECK(true);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.dos_program",
                                        {
                                            {"real mode", [](const auto &) { testRealMode(); }},
                                            {"other formats", [](const auto &) { testOtherFormats(); }},
                                            {"DJGPP", [](const auto &) { testDjgpp(); }},
                                            {"extended", [](const auto &) { testExtended(); }},
                                            {"cut short", [](const auto &) { testCut(); }},
                                        });
