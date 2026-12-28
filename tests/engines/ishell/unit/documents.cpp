// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// iShell's unit tests: the archive of documents and the documents' text.

#include "engines/ishell/formats/document.h"
#include "engines/ishell/formats/media_db.h"

#include "tests/support/big_endian_writer.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::ishell;

namespace {

constexpr int kDirectorySize = 0x0c + 2 * 18;

std::vector<uint8_t> makeIndex(uint32_t size) {
    test::BigEndianWriter w;
    w.zeros(10).u16(2);
    w.u16(7).u32(kDirectorySize).u32(2 * 25).u32(2).u32(21);
    w.u16(9).u32(kDirectorySize + 2 * 25).u32(2 * 11).u32(0).u32(0);
    const auto name = [&](const std::string &s, int first) {
        w.add({s.begin(), s.end()}).zeros(21 - s.size()).u16(first).u16(1);
    };
    name("ONTENT/B.K", 2);
    name("ONTENT/A.K", 1);
    w.u16(1).u32(0).u32(3).u8(0);
    w.u16(2).u32(3).u32(size).u8(0);
    return w.data;
}

void testArchive() {
    MediaDb db;
    CHECK(!db.parse(makeIndex(2), {'o', 'n', 'e', '2', '2'}));
    CHECK(db.entries().size() == 2 && db.entries()[0].name == "B.K");
    std::string text;
    CHECK(db.read("a.k", text) && text == "one");
    CHECK(db.read("B.k", text) && text == "22");
    CHECK(!db.read("c.k", text));
}

void testDamagedArchive() {
    MediaDb db;
    CHECK(bool(db.parse(makeIndex(3), {'o', 'n', 'e', '2', '2'})));
    CHECK(bool(db.parse({}, {})));
    std::vector<uint8_t> cut = makeIndex(2);
    cut.resize(kDirectorySize + 30);
    CHECK(bool(db.parse(cut, {'o', 'n', 'e', '2', '2'})));
}

void testDocument() {
    const char *text =
        "module oRoot1 is cBox\r\n"
        "with\r\n"
        "\tFlags is $00000152; -- its editor's\r\n"
        "\trelease Editor:\r\n\t\tIOWindow is {$1, $2};\r\n\tend;\r\n"
        "\tName is \"A \\\"b\\\" \\$41\"; Width is 640; X is -2; pan is 46.75;\r\n"
        "\tShown is false; Duration is 1; Duration is 2;\r\n"
        "\tRegion is {$FFFF000A, $00010002};\r\n"
        "\tElements is [ oBox2 ];\r\n"
        "\tEvents is [ cMouseDownEvent with Commands is [ cQuitCommand with end, cB with end ]; end ];\r\n"
        "end;\r\n"
        "object oBox2 is cBox with end;\r\n";
    Document document;
    CHECK(!parseDocument(text, document));
    CHECK(document.root && document.objects.size() == 2 && document.find("oBox2") && !document.find("oBox3"));
    if (!document.root)
        return;
    const Object &root = *document.root;
    CHECK(root.type == "cBox" && root.name == "oRoot1" && root.line == 1);
    CHECK(root.text("Name") == "A \"b\" A" && root.number("Width") == 640 && root.number("X") == -2);
    CHECK(root.real("pan") == 46.75 && !root.flag("Shown", true) && root.flag("Enabled", true));
    CHECK(root.number("Duration") == 2 && root.get("IOWindow").kind == Value::Kind::kNone);
    CHECK(root.get("Region").data == std::vector<uint32_t>({0xffff000a, 0x00010002}));
    CHECK(root.get("Elements").list.size() == 1 && root.get("Elements").list[0].is("oBox2"));
    const Value &events = root.get("Events");
    CHECK(events.list.size() == 1 && events.list[0].object->get("Commands").list.size() == 2);
}

// The runtime's own lists of cursors have methods, which are passed over.
void testMethods() {
    Document document;
    CHECK(!parseDocument("module oList is cCursorList has Start(x) do x.In := oArrow; end; with URL is \"a.pic\"; end;",
                         document));
    CHECK(document.root && document.root->text("URL") == "a.pic");
}

void testDamagedDocuments() {
    Document document;
    for (const char *text : {"", "object oA is cBox with end;", "module", "module oA is 3;", "module oA is cBox with",
                             "module oA is cBox with X is ; end;", "module oA is cBox with X is [1; end;",
                             "module oA is cBox with X is \"a; end;", "module oA is cBox with X is {a}; end;"})
        CHECK(bool(parseDocument(text, document)));
    const Error err = parseDocument("module oA is cBox\nwith\nX 3; end;", document);
    CHECK(err.message == "line 3: \"is\" expected");
    std::string deep = "module oA is cBox with X is ";
    deep.append(100000, '[');
    CHECK(bool(parseDocument(deep, document)));
}

} // namespace

static const reluva::test::Suite
    kSuite("ishell.unit.documents",
           {
               {"archive", [](const std::filesystem::path &) { testArchive(); }},
               {"damaged archive", [](const std::filesystem::path &) { testDamagedArchive(); }},
               {"document", [](const std::filesystem::path &) { testDocument(); }},
               {"methods", [](const std::filesystem::path &) { testMethods(); }},
               {"damaged documents", [](const std::filesystem::path &) { testDamagedDocuments(); }},
           });
