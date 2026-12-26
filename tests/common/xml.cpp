// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The XML reader (docs/common/xml.md), on documents written here.
//
//   reluva-tests common.unit.xml

#include "common/xml.h"
#include "tests/support/test.h"

#include <filesystem>
#include <string>

using namespace reluva;

namespace {

void testTree() {
    const char *const doc = "<?xml version=\"1.0\"?>\n"
                            "<!-- before -->\n"
                            "<Menu name=\"main\" size='3'>\n"
                            "  <Button id=\"a\" label=\"Go &amp; see\"/>\n"
                            "  <Button id=\"b\">Text &lt;here&gt; &#65;&#x42;<![CDATA[<raw>]]></Button>\n"
                            "  <?skip this?><!-- inside -->\n"
                            "</Menu>\n";
    xml::Document d;
    CHECK(!xml::read(doc, d));
    CHECK(d.version == "1.0" && d.encoding.empty());
    CHECK(d.root.name == "Menu" && d.root.attributes.size() == 2 && d.root.line == 3);
    CHECK(d.root.attribute("size") && *d.root.attribute("size") == "3");
    CHECK(!d.root.attribute("Size") && d.root.attributeIgnoreCase("Size"));
    CHECK(d.root.children.size() == 2);
    if (d.root.children.size() != 2)
        return;
    CHECK(*d.root.children[0].attribute("label") == "Go & see" && d.root.children[0].line == 4);
    CHECK(d.root.children[1].text == "Text <here> AB<raw>");
    CHECK(d.root.child("Button") == &d.root.children[0] && !d.root.child("Nothing"));
}

void testWhiteSpace() {
    xml::Document d;
    // Line ends become LF in text, and white space in attributes spaces; a reference to a tab stays one.
    CHECK(!xml::read("<a v=\"x\ty\r\nz&#9;\">one\r\ntwo\rthree</a>", d));
    CHECK(*d.root.attribute("v") == "x y z\t" && d.root.text == "one\ntwo\nthree");
    CHECK(!xml::read("<a\n\nb='1'\n/>", d) && d.root.line == 1 && *d.root.attribute("b") == "1");
    CHECK(!xml::read("<!DOCTYPE a [ <!ENTITY e \"x>\"> ]><a/>", d) && d.root.name == "a");
}

void testEncodings() {
    xml::Document d;
    // A Windows-1252 e acute and a euro sign, as the document says it is.
    CHECK(!xml::read("<?xml version=\"1.0\" encoding=\"windows-1252\"?><a t=\"\xe9\">\x80</a>", d));
    CHECK(d.encoding == "windows-1252" && *d.root.attribute("t") == "\xc3\xa9" && d.root.text == "\xe2\x82\xac");
    CHECK(!xml::read("<?xml version='1.0' encoding='ISO-8859-1'?><a>\x80</a>", d) && d.root.text == "\xc2\x80");
    // Undeclared: UTF-8, unless the reader is told otherwise.
    CHECK(xml::read("<a>\xe9</a>", d));
    xml::ReadOptions cp1252;
    cp1252.defaultEncoding = "windows-1252";
    CHECK(!xml::read("<a>\xe9</a>", d, cp1252) && d.root.text == "\xc3\xa9");
    CHECK(!xml::read("\xef\xbb\xbf<a>\xc3\xa9&#x20AC;</a>", d) && d.root.text == "\xc3\xa9\xe2\x82\xac");
    CHECK(xml::read("<?xml version=\"1.0\" encoding=\"us-ascii\"?><a>\xe9</a>", d));
    CHECK(xml::read(std::string("\xff\xfe<\0a\0/\0>\0", 10), d));
    CHECK(xml::read("<?xml version=\"1.0\" encoding=\"shift_jis\"?><a/>", d));
    CHECK(xml::isSupportedEncoding("UTF-8") && xml::isSupportedEncoding("Windows-1252") &&
          !xml::isSupportedEncoding("utf-16"));
    // Overlong forms and surrogates aren't UTF-8.
    CHECK(xml::read("<a>\xc0\xaf</a>", d) && xml::read("<a>\xed\xa0\x80</a>", d) && xml::read("<a>\xe2\x82</a>", d));
}

void testNotWellFormed() {
    xml::Document d;
    const char *const bad[] = {
        "",
        "text",
        "<a>",
        "<a></b>",
        "<a><b></a></b>",
        "<a x=\"1\" x=\"2\"/>",
        "<a x=1/>",
        "<a x=\"<\"/>",
        "<a>&nbsp;</a>",
        "<a>& b</a>",
        "<a>&#0;</a>",
        "<a>&#xD800;</a>",
        "<a>&#1114112;</a>",
        "<a>]]></a>",
        "<a/><b/>",
        "<a/>text",
        "<a><!-- no end</a>",
        "<a><![CDATA[ no end</a>",
        "<a x=\"1\"y=\"2\"/>",
        "<1a/>",
        "<a><?xml version=\"1.0\"?></a>",
        "<?xml version=\"1.0\" colour=\"red\"?><a/>",
    };
    for (const char *doc : bad) {
        const Error err = xml::read(doc, d);
        CHECK(err);
        if (!err)
            std::fprintf(stderr, "  read: %s\n", doc);
    }
    const Error err = xml::read("<a>\n<b>\n</a>", d);
    CHECK(err && err.message.find("line 3") == 0);
}

void testDepth() {
    std::string deep;
    for (int i = 0; i < 300; ++i)
        deep += "<e>";
    for (int i = 0; i < 300; ++i)
        deep += "</e>";
    xml::Document d;
    CHECK(xml::read(deep, d));
    xml::ReadOptions options;
    options.maxDepth = 300;
    CHECK(!xml::read(deep, d, options));
    // Cut anywhere, it's an error, never a crash.
    const std::string doc = "<?xml version=\"1.0\"?><a b=\"&amp;\"><c>&#x41;<![CDATA[x]]></c><!-- c --></a>";
    for (size_t cut = 0; cut < doc.size(); ++cut)
        CHECK(xml::read(doc.substr(0, cut), d));
}

test::Case plain(const char *name, void (*fn)()) {
    return {name, [fn](const std::filesystem::path &) { fn(); }};
}

const test::Suite kSuite("common.unit.xml", {plain("tree", testTree), plain("white space", testWhiteSpace),
                                             plain("encodings", testEncodings),
                                             plain("not well formed", testNotWellFormed), plain("depth", testDepth)});

} // namespace
