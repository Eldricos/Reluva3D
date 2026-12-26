// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// 32-bit LE and LX programs, built here: found behind a DOS extender, their
// tables read, their objects loaded at their own addresses and at others
// with the fixups applied, and packed ones refused.
//
//   reluva-tests common.unit.le

#include "common/bytes.h"
#include "common/exe_packer.h"
#include "common/le.h"
#include "tests/support/le_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using Bytes = std::vector<uint8_t>;
using test::TestLe;
using test::TestLeObject;

constexpr uint32_t kCode = 0x10000;
constexpr uint32_t kData = 0x50000;

// A program as Watcom's linker and DOS/4GW's binder would lay it out: the
// extender (an MZ program of its own, whose e_lfanew leads nowhere) and then
// the program's stub. Code of a page and a half, data of a page.
TestLe boundProgram() {
    TestLe le;
    le.extender.assign(0x300, 0);
    le.extender[0] = 'M';
    le.extender[1] = 'Z';
    const std::string text = "DOS/4GW Protected Mode Run-time";
    std::copy(text.begin(), text.end(), le.extender.begin() + 0x100);
    TestLeObject code;
    code.data.assign(0x1800, 0x90);
    code.base = kCode;
    TestLeObject data;
    data.data.assign(0x1000, 0);
    data.data[0x10] = 'H';
    data.data[0x11] = 'i';
    data.base = kData;
    data.flags = 0x2003; // readable, writable, 32-bit
    le.objects = {code, data};
    le.eip = 0x123;
    le.espObject = 2;
    le.esp = 0xff0;
    // Page 1: a pointer to the data's "Hi" at 0x100, and one that crosses into
    // page 2 (listed again there, from before its start); a list of two to the
    // data's start; a self-relative call to the code's 0x200.
    le.fixups = {
        {},
        {},
    };
    auto add = [&](size_t page, const Bytes &r) { le.fixups[page].insert(le.fixups[page].end(), r.begin(), r.end()); };
    add(0, test::leFixup(7, 0x100, 2, 0x10));
    add(0, test::leFixup(7, 0xffe, 2, 0x20));
    add(0, test::leFixupList(7, {0x200, 0x208}, 2, 0));
    add(0, test::leFixup(8, 0x301, 1, 0x200));
    add(1, test::leFixup(7, -2, 2, 0x20));
    le.exports = {{"START", 1}};
    le.description = "A test program";
    // Ordinal 1: a 32-bit entry in object 1; then two unused; then 4 in object 2.
    le.entries = {1, 3, 1, 0, 0x03, 0x23, 0x01, 0, 0, 2, 0, 1, 3, 2, 0, 0x01, 0x40, 0, 0, 0};
    return le;
}

void testFound() {
    const TestLe le = boundProgram();
    const Bytes file = test::writeLe(le);
    LeImage image;
    CHECK(!parseLe(file, image));
    CHECK(!image.lx);
    CHECK(image.stub == 0x300);
    CHECK(image.header == 0x340);
    CHECK(image.cpu == 2 && image.system == 1);
    CHECK(image.pageSize == 0x1000);
    CHECK(image.objects.size() == 2);
    CHECK(image.objects[0].base == kCode && image.objects[0].size == 0x1800 && image.objects[0].isCode());
    CHECK(image.objects[0].firstPage == 1 && image.objects[0].pageCount == 2);
    CHECK(image.objects[1].firstPage == 3 && image.objects[1].pageCount == 1 && image.objects[1].isWritable());
    CHECK(!image.objects[1].isCode() && image.objects[1].is32Bit());
    // The data pages' field is from the program's own stub, not the file's start.
    CHECK(image.pages.size() == 3);
    CHECK(image.pages[1].offset == image.pages[0].offset + 0x1000);
    CHECK(image.pages[2].size == 0x1000 && image.lastPageOrShift == 0x1000);
    CHECK(file[image.pages[0].offset] == 0x90);
    CHECK(image.eipObject == 1 && image.eip == 0x123);
    CHECK(image.address(image.eipObject, image.eip) == kCode + 0x123);
    CHECK(image.address(image.espObject, image.esp) == kData + 0xff0);
    CHECK(image.name == "TEST");
    CHECK(image.residentNames.size() == 1 && image.residentNames[0].name == "START");
    CHECK(image.description == "A test program");

    CHECK(image.entries.size() == 2);
    const LeImage::Entry *start = image.entry(1);
    CHECK(start && start->object == 1 && start->offset == 0x123 && start->flags == 3);
    const LeImage::Entry *four = image.entry(4);
    CHECK(four && four->object == 2 && four->offset == 0x40 && four->kind == LeImage::Entry::k32Bit);
    CHECK(!image.entry(2));

    std::vector<LeFixup> fixups;
    CHECK(!readLeFixups(file, image, fixups));
    CHECK(fixups.size() == 6);
    if (fixups.size() == 6) {
        CHECK(fixups[0].page == 0 && fixups[0].offset == 0x100 && fixups[0].object == 2 &&
              fixups[0].targetOffset == 0x10);
        CHECK(fixups[0].source() == LeFixup::kOffset32 && fixups[0].target() == LeFixup::kInternal);
        CHECK(fixups[2].offset == 0x200 && fixups[3].offset == 0x208 && fixups[3].object == 2);
        CHECK(fixups[4].source() == LeFixup::kRelative32 && fixups[4].targetOffset == 0x200);
        CHECK(fixups[5].page == 1 && fixups[5].offset == -2);
    }

    // The object as the file has it, and the data object's last bytes zeros.
    std::vector<uint8_t> code;
    CHECK(!readLeObject(file, image, 1, code));
    CHECK(code.size() == 0x1800 && code[0x17ff] == 0x90);
    std::vector<uint8_t> data;
    CHECK(!readLeObject(file, image, 2, data));
    CHECK(data.size() == 0x1000 && data[0x10] == 'H' && data[0xfff] == 0);
    CHECK(readLeObject(file, image, 3, data));
}

void testLoaded() {
    const Bytes file = test::writeLe(boundProgram());
    LeImage image;
    CHECK(!parseLe(file, image));
    std::vector<LeLoadedObject> objects;
    CHECK(!loadLe(file, image, {}, objects));
    CHECK(objects.size() == 2);
    if (objects.size() != 2)
        return;
    CHECK(objects[0].address == kCode && objects[1].address == kData);
    CHECK(readLE32(&objects[0].bytes[0x100]) == kData + 0x10);
    CHECK(readLE32(&objects[0].bytes[0xffe]) == kData + 0x20);
    CHECK(readLE32(&objects[0].bytes[0x200]) == kData && readLE32(&objects[0].bytes[0x208]) == kData);
    // From the end of its four bytes: 0x200 - 0x305.
    CHECK(readLE32(&objects[0].bytes[0x301]) == uint32_t(0x200 - 0x305));
    CHECK(objects[0].bytes[0x300] == 0x90);

    // Elsewhere, as a DOS extender puts them.
    LeLoadOptions options;
    options.addresses = {0x400000, 0x480000};
    CHECK(!loadLe(file, image, options, objects));
    CHECK(readLE32(&objects[0].bytes[0x100]) == 0x480010);
    CHECK(readLE32(&objects[0].bytes[0xffe]) == 0x480020);
    // A self-relative call within the code doesn't change.
    CHECK(readLE32(&objects[0].bytes[0x301]) == uint32_t(0x200 - 0x305));
    options.addresses = {0x400000};
    CHECK(loadLe(file, image, options, objects));
}

void testSelectorsImportsAndEntries() {
    TestLe le = boundProgram();
    le.fixups = {test::leFixup(2, 0x10, 2, 0)};
    Bytes file = test::writeLe(le);
    LeImage image;
    CHECK(!parseLe(file, image));
    std::vector<LeLoadedObject> objects;
    const Error noSelector = loadLe(file, image, {}, objects);
    CHECK(noSelector && noSelector.message.find("selector") != std::string::npos);
    LeLoadOptions options;
    options.selectors = {0x08, 0x10};
    CHECK(!loadLe(file, image, options, objects));
    CHECK(objects.size() == 2 && readLE16(&objects[0].bytes[0x10]) == 0x10);

    // To entry 4, data's 0x40, and 8 more.
    le.fixups = {test::leFixupEntry(7, 0x20, 4, 8)};
    file = test::writeLe(le);
    CHECK(!parseLe(file, image));
    std::vector<LeFixup> fixups;
    CHECK(!readLeFixups(file, image, fixups));
    CHECK(fixups.size() == 1 && fixups[0].target() == LeFixup::kEntry && fixups[0].object == 4 &&
          fixups[0].additive == 8);
    CHECK(!loadLe(file, image, {}, objects));
    CHECK(objects.size() == 2 && readLE32(&objects[0].bytes[0x20]) == kData + 0x48);

    le.fixups = {test::leFixupImport(7, 0x20, 1, 5)};
    le.imports = {"DOSCALLS"};
    file = test::writeLe(le);
    CHECK(!parseLe(file, image));
    CHECK(image.importNames.size() == 1 && image.importNames[0] == "DOSCALLS");
    CHECK(!readLeFixups(file, image, fixups));
    CHECK(fixups.size() == 1 && fixups[0].target() == LeFixup::kImportOrdinal && fixups[0].object == 1 &&
          fixups[0].targetOffset == 5);
    const Error imported = loadLe(file, image, {}, objects);
    CHECK(imported && imported.message.find("DOSCALLS") != std::string::npos);

    le.fixups = {test::leFixup(7, 0x20, 3, 0)};
    file = test::writeLe(le);
    CHECK(!parseLe(file, image));
    CHECK(readLeFixups(file, image, fixups));
}

void testLx() {
    TestLe le;
    le.lx = true;
    le.stub = false;
    le.shift = 4;
    TestLeObject code;
    code.data.assign(0x1234, 0xc3);
    code.base = 0x10000;
    TestLeObject data;
    data.data.assign(0x2000, 0x55);
    data.size = 0x3000;
    data.base = 0x20000;
    data.flags = 0x2003;
    data.pageKinds = {0, 3}; // the second zero-filled
    le.objects = {code, data};
    le.fixups = {test::leFixup(7, 4, 2, 0x100)};
    const Bytes file = test::writeLe(le);
    LeImage image;
    CHECK(!parseLe(file, image));
    CHECK(image.lx && image.stub == 0 && image.header == 0);
    CHECK(image.lastPageOrShift == 4);
    CHECK(image.pages.size() == 4);
    // LX pages are as long as they say, at shifted places.
    CHECK(image.pages[1].size == 0x234 && image.pages[0].size == 0x1000);
    CHECK(image.pages[1].offset % 16 == 0 && image.pages[1].offset >= image.pages[0].offset + 0x1000);
    CHECK(image.pages[3].kind == LeImage::Page::kZeroFilled);
    std::vector<uint8_t> bytes;
    CHECK(!readLeObject(file, image, 1, bytes));
    CHECK(bytes.size() == 0x1234 && bytes[0x1233] == 0xc3);
    CHECK(!readLeObject(file, image, 2, bytes));
    CHECK(bytes.size() == 0x3000 && bytes[0xfff] == 0x55 && bytes[0x1000] == 0 && bytes[0x2fff] == 0);
    std::vector<LeLoadedObject> objects;
    CHECK(!loadLe(file, image, {}, objects));
    CHECK(objects.size() == 2 && readLE32(&objects[0].bytes[4]) == 0x20100);
}

void testRefused() {
    TestLe le;
    le.lx = true;
    TestLeObject code;
    code.data.assign(0x100, 0);
    code.pageKinds = {1};
    le.objects = {code};
    Bytes file = test::writeLe(le);
    LeImage image;
    CHECK(!parseLe(file, image));
    std::vector<uint8_t> bytes;
    Error e = readLeObject(file, image, 1, bytes);
    CHECK(e && e.message.find("iterated") != std::string::npos);
    le.objects[0].pageKinds = {5};
    file = test::writeLe(le);
    CHECK(!parseLe(file, image));
    e = readLeObject(file, image, 1, bytes);
    CHECK(e && e.message.find("compressed") != std::string::npos);
    std::vector<LeLoadedObject> objects;
    CHECK(loadLe(file, image, {}, objects));

    // UPX's mark in the program.
    le.objects[0].pageKinds = {};
    le.objects[0].data[0x10] = 'U';
    le.objects[0].data[0x11] = 'P';
    le.objects[0].data[0x12] = 'X';
    le.objects[0].data[0x13] = '!';
    file = test::writeLe(le);
    e = parseLe(file, image);
    CHECK(e && e.message == "packed with UPX");

    // A real-mode program packed by LZEXE, which has no LE header to find.
    Bytes mz(0x200, 0);
    mz[0] = 'M';
    mz[1] = 'Z';
    mz[2] = 0;
    mz[4] = 1;
    mz[0x1c] = 'L';
    mz[0x1d] = 'Z';
    mz[0x1e] = '9';
    mz[0x1f] = '1';
    e = parseLe(mz, image);
    CHECK(e && e.message == "packed with LZEXE");
    CHECK(findExePacker(mz) == "LZEXE");
    mz[0x1c] = 0;
    e = parseLe(mz, image);
    CHECK(e && e.message == "no LE or LX header found");
    CHECK(findExePacker(mz).empty());
}

// Cut short at every length, nothing is read past the end.
void testCut() {
    TestLe le = boundProgram();
    le.extender.clear();
    le.pageSize = 0x100;
    le.objects[0].data.resize(0x180);
    le.objects[1].data.resize(0x100);
    le.fixups = {test::leFixup(7, 0x10, 2, 0x10), test::leFixupList(7, {0x20, -2}, 2, 0)};
    const Bytes file = test::writeLe(le);
    LeImage whole;
    CHECK(!parseLe(file, whole));
    int parsed = 0;
    for (size_t n = 0; n < file.size(); ++n) {
        const Bytes cut(file.begin(), file.begin() + long(n));
        LeImage image;
        if (parseLe(cut, image))
            continue;
        ++parsed;
        std::vector<LeFixup> fixups;
        (void)readLeFixups(cut, image, fixups);
        std::vector<LeLoadedObject> objects;
        (void)loadLe(cut, image, {}, objects);
    }
    CHECK(parsed > 0);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.le",
           {
               {"found behind an extender", [](const auto &) { testFound(); }},
               {"loaded", [](const auto &) { testLoaded(); }},
               {"selectors, imports and entries", [](const auto &) { testSelectorsImportsAndEntries(); }},
               {"LX", [](const auto &) { testLx(); }},
               {"refused", [](const auto &) { testRefused(); }},
               {"cut short", [](const auto &) { testCut(); }},
           });
