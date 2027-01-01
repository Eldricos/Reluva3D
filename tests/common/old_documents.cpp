// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What came on setup disks with old Windows games: files packed by
// COMPRESS.EXE, cabinets, and Windows Write's documents. All made here.
//
//   reluva-tests common.unit.old_documents

#include "common/bytes.h"
#include "common/ms_cabinet.h"
#include "common/ms_compress.h"
#include "common/winwrite.h"
#include "image/write_html.h"
#include "tests/support/ms_cabinet_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

using Bytes = std::vector<uint8_t>;

Bytes bytesOf(const std::string &s) {
    return {s.begin(), s.end()};
}

void add(Bytes &to, const Bytes &more) {
    to.insert(to.end(), more.begin(), more.end());
}

void add16(Bytes &to, uint32_t v) {
    add(to, {uint8_t(v), uint8_t(v >> 8)});
}

void add32(Bytes &to, uint32_t v) {
    add16(to, v);
    add16(to, v >> 16);
}

std::string expanded(const Bytes &file) {
    Bytes out;
    if (expandFile(file, out))
        return "failed";
    return {out.begin(), out.end()};
}

// "abcabcabc" and three spaces: three bytes, a copy of them, and one of the
// spaces the window starts with. `start` is where the first byte goes in it.
Bytes lzssData(uint32_t start) {
    const auto copy = [](uint32_t from, uint32_t length) {
        return Bytes{uint8_t(from), uint8_t((from >> 4 & 0xf0) | (length - 3))};
    };
    Bytes data = {0x07, 'a', 'b', 'c'};
    add(data, copy(start, 6));
    add(data, copy(100, 3));
    return data;
}

const std::string kUnpacked = "abcabcabc   ";

Bytes szdd() {
    Bytes file = {'S', 'Z', 'D', 'D', 0x88, 0xf0, 0x27, 0x33, 'A', 'E'};
    add32(file, uint32_t(kUnpacked.size()));
    add(file, lzssData(4096 - 16));
    return file;
}

Bytes kwaj(int method, const Bytes &data, bool sized = true) {
    Bytes extras;
    if (sized)
        add32(extras, uint32_t(kUnpacked.size()));
    add16(extras, 0x1234); // what flag 2 has
    add16(extras, 3);
    add(extras, {1, 2, 3});
    add(extras, bytesOf("SETUP"));
    extras.push_back(0);
    add(extras, bytesOf("EXE"));
    extras.push_back(0);
    Bytes file = {'K', 'W', 'A', 'J', 0x88, 0xf0, 0x27, 0xd1};
    add16(file, uint32_t(method));
    add16(file, uint32_t(14 + extras.size()));
    add16(file, sized ? 0x1f : 0x1e);
    add(file, extras);
    add(file, data);
    return file;
}

// Bits as KWAJ's method 3 has them, most significant first.
struct Bits {
    Bytes bytes;
    int used = 0;
    void put(uint32_t value, int count) {
        for (int i = count - 1; i >= 0; --i, ++used) {
            if (used % 8 == 0)
                bytes.push_back(0);
            bytes.back() |= uint8_t((value >> i & 1) << (7 - used % 8));
        }
    }
};

// The same text by method 3, its lists of code lengths written each way
// there is: all the same (0), as steps (1 and 2) and in full (3).
Bytes lzhData() {
    Bits b;
    for (const uint32_t way : {1u, 2u, 3u, 0u, 0u, 0u})
        b.put(way, 4);
    // Copies: all of 4 bits, but the first given by itself.
    b.put(4, 4);
    for (int i = 1; i < 16; ++i)
        b.put(0, 1);
    // Copies after a run: 4 bits, each "no change".
    b.put(4, 4);
    for (int i = 1; i < 16; ++i)
        b.put(1, 2);
    // Runs: 5 bits each.
    for (int i = 0; i < 32; ++i)
        b.put(5, 4);
    b.put(0, 4); // a run
    b.put(2, 5); // of three
    for (const char c : {'a', 'b', 'c'})
        b.put(uint8_t(c), 8);
    b.put(4, 4); // a copy of six
    b.put(0, 6); // from three back
    b.put(3, 6);
    b.put(1, 4); // a copy of three
    b.put(1, 6); // from 100 back: spaces
    b.put(36, 6);
    return b.bytes;
}

void testCompressed() {
    const Bytes packed = szdd();
    CHECK(isCompressedFile(packed) && !isCompressedFile(bytesOf("MZ")));
    CHECK(expanded(packed) == kUnpacked);
    CHECK(expandedName("setup.ex_", packed) == "setup.exe" && expandedName("SETUP.EX$", packed) == "SETUP.EXE");
    CHECK(expandedName("SETUP.EXE", packed) == "SETUP.EXE");

    Bytes qbasic = {'S', 'Z', ' ', 0x88, 0xf0, 0x27, 0x33, 0xd1};
    add32(qbasic, uint32_t(kUnpacked.size()));
    add(qbasic, lzssData(4096 - 18));
    CHECK(expanded(qbasic) == kUnpacked && expandedName("A.EX_", qbasic) == "A.EX_");

    Bytes inverted = bytesOf(kUnpacked);
    for (uint8_t &b : inverted)
        b ^= 0xff;
    // Two deflate blocks, stored and with fixed codes: the second copies
    // from the first ("abcabcabc", then three spaces).
    Bytes zip = {16, 0, 'C', 'K', 1, 9, 0, 0xf6, 0xff};
    add(zip, bytesOf("abcabcabc"));
    zip[0] = uint8_t(zip.size() - 2);
    const Bytes spaces = {'C', 'K', 1, 3, 0, 0xfc, 0xff, ' ', ' ', ' '};
    add16(zip, uint32_t(spaces.size()));
    add(zip, spaces);
    add16(zip, 0);
    const std::vector<std::pair<int, Bytes>> methods = {
        {0, bytesOf(kUnpacked)}, {1, inverted}, {2, lzssData(4096 - 18)}, {3, lzhData()}, {4, zip}};
    for (const auto &[method, data] : methods) {
        const Bytes file = kwaj(method, data);
        CHECK(expanded(file) == kUnpacked);
        CHECK(expanded(kwaj(method, data, false)) == kUnpacked);
        CHECK(expandedName("setup.ex_", file) == "setup.exe" && expandedName("X", file) == "SETUP.EXE");
        // Cut anywhere, it's said to be.
        for (size_t size = 0; size < file.size() - 2; ++size) {
            Bytes out;
            const bool cutData = size < file.size() - (method == 4 ? 3 : 1);
            CHECK(!cutData || expandFile(std::span(file).first(size), out));
        }
        Bytes out;
        CHECK(expandFile(file, out, kUnpacked.size() - 1));
        CHECK(expandFile(kwaj(method, data, false), out, kUnpacked.size() - 1));
    }
    CHECK(expanded(kwaj(5, {})) == "failed");
    // A name that would leave the folder isn't used.
    Bytes escaping = kwaj(0, bytesOf(kUnpacked));
    escaping[14 + 4 + 2 + 5] = '/';
    CHECK(expandedName("SETUP.EX_", escaping) == "SETUP.EX_");
}

void testMoreInflate() {
    // A copy from the block before: deflate's fixed codes for a length of 9
    // (263) at a distance of 9 (6, one more bit), then the end (256).
    Bits lsb;
    lsb.put(1, 1);
    lsb.put(2, 2); // fixed codes, 01 with its low bit first
    lsb.put(263 - 256, 7);
    lsb.put(6, 5);
    lsb.put(0, 2);
    lsb.put(0, 7);
    Bytes block;
    for (const uint8_t b : lsb.bytes) {
        uint8_t r = 0;
        for (int i = 0; i < 8; ++i)
            r |= uint8_t((b >> i & 1) << (7 - i));
        block.push_back(r);
    }
    Bytes data = {14 + 2, 0, 'C', 'K', 1, 9, 0, 0xf6, 0xff};
    add(data, bytesOf("abcdefghi"));
    add16(data, uint32_t(block.size() + 2));
    add(data, bytesOf("CK"));
    add(data, block);
    Bytes out;
    CHECK(!expandFile(kwaj(4, data, false), out));
    CHECK(std::string(out.begin(), out.end()) == "abcdefghiabcdefghi");
}

// A Write document of paragraphs, each with its own formatting.
struct Written {
    Bytes text;
    std::vector<std::pair<size_t, Bytes>> characters; // where each ends, and its properties
    std::vector<std::pair<size_t, Bytes>> paragraphs;

    void run(const std::string &s, const Bytes &properties = {}) {
        add(text, bytesOf(s));
        characters.push_back({text.size(), properties});
    }
    void end(const Bytes &properties = {}) {
        run("\r\n");
        paragraphs.push_back({text.size(), properties});
    }
    static void pad(Bytes &b) { b.resize((b.size() + 127) / 128 * 128); }

    static void addPages(Bytes &file, const std::vector<std::pair<size_t, Bytes>> &stretches) {
        size_t from = 128;
        for (size_t i = 0; i < stretches.size();) {
            Bytes page(128);
            writeLE32(page.data(), uint32_t(from));
            size_t propertiesAt = 127;
            size_t count = 0;
            for (; i < stretches.size(); ++i, ++count) {
                const auto &[to, properties] = stretches[i];
                const size_t entry = 4 + count * 6;
                if (entry + 6 > propertiesAt - (properties.size() + 1))
                    break;
                size_t offset = 0xffff;
                if (!properties.empty()) {
                    propertiesAt -= properties.size() + 1;
                    page[propertiesAt] = uint8_t(properties.size());
                    std::copy(properties.begin(), properties.end(), page.begin() + ptrdiff_t(propertiesAt) + 1);
                    offset = propertiesAt - 4;
                }
                from = 128 + to;
                writeLE32(&page[entry], uint32_t(from));
                writeLE16(&page[entry + 4], uint16_t(offset));
            }
            page[127] = uint8_t(count);
            add(file, page);
        }
    }

    Bytes file() const {
        Bytes f(128);
        add(f, text);
        pad(f);
        addPages(f, characters);
        const size_t paragraphPage = f.size() / 128;
        addPages(f, paragraphs);
        const size_t sectionPage = f.size() / 128;
        Bytes section = {16};
        section.resize(128);
        writeLE16(&section[15], 7200);
        add(f, section);
        const size_t tablePage = f.size() / 128;
        f.resize(f.size() + 128);
        const size_t fontPage = f.size() / 128;
        add(f, {2, 0, 6, 0, 0x20, 'H', 'e', 'l', 'v', 0, 0xff, 0xff}); // the second on the next page
        pad(f);
        add(f, {9, 0, 0x10, 'T', 'm', 's', ' ', '"', 'R', '<', 0});
        pad(f);
        writeLE16(&f[0], 0xbe31);
        writeLE16(&f[4], 0xab00);
        writeLE32(&f[14], uint32_t(128 + text.size()));
        for (const auto &[at, page] : std::vector<std::pair<size_t, size_t>>{{9, paragraphPage},
                                                                             {10, sectionPage},
                                                                             {11, sectionPage},
                                                                             {12, tablePage},
                                                                             {13, fontPage},
                                                                             {14, fontPage}})
            writeLE16(&f[at * 2], uint16_t(page));
        writeLE16(&f[96], uint16_t(f.size() / 128));
        return f;
    }
};

Bytes paragraph(int align, int kind = 0) {
    Bytes p = {61, uint8_t(align), 30, 0, 0, 0, 0xd0, 0x02, 0x30, 0xfd, 0xe0, 0x01};
    p.resize(17);
    p[16] = uint8_t(kind);
    return p;
}

// A picture's paragraph: its header, and what follows.
std::string pictureBytes(uint16_t mode, const Bytes &data, const Bytes &bitmap = {}) {
    Bytes h(40);
    writeLE16(&h[0], mode);
    writeLE16(&h[2], 2540); // an inch by two, in hundredths of a millimetre
    writeLE16(&h[4], 5080);
    if (mode != 0x88) {
        writeLE16(&h[10], 1440);
        writeLE16(&h[12], 2880);
    }
    if (mode == 0xe4)
        writeLE16(&h[16], uint16_t(data.size()));
    std::copy(bitmap.begin(), bitmap.end(), h.begin() + 16);
    writeLE16(&h[30], 40);
    if (mode != 0xe4)
        writeLE32(&h[32], uint32_t(data.size()));
    writeLE16(&h[36], 500); // half as wide
    writeLE16(&h[38], 1000);
    add(h, data);
    return {h.begin(), h.end()};
}

void addString(Bytes &to, const std::string &s) {
    add32(to, uint32_t(s.size() + 1));
    add(to, bytesOf(s));
    to.push_back(0);
}

// A metafile that sets its window, then fills it with black.
Bytes blackMetafile() {
    Bytes m;
    for (const uint32_t v : {1, 9, 0x300, 0, 0, 1, 0, 0, 0})
        add16(m, v);
    const auto record = [&](uint32_t function, const std::vector<uint32_t> &words) {
        add32(m, uint32_t(3 + words.size()));
        add16(m, function);
        for (const uint32_t w : words)
            add16(m, w);
    };
    record(0x020b, {0, 0});
    record(0x020c, {10, 10});
    record(0x02fc, {0, 0, 0, 0}); // a black brush
    record(0x012d, {0});
    record(0x041b, {11, 11, 0, 0});
    record(0, {});
    writeLE32(&m[6], uint32_t(m.size() / 2));
    return m;
}

void testWrite() {
    Written w;
    w.run("Top ");
    w.run("(page)", {1, 0, 24, 0x40});
    w.end(paragraph(0, 2));
    w.run("Foot");
    w.end(paragraph(0, 3));
    w.run("Bold", {1, 1, 40});
    w.run(" <& \xe9\t", {1, 2 | 1 << 2, 20, 1});
    w.run("2", {1, 0, 24, 0, 0, 0xfa}); // six half points down
    w.end(paragraph(1));
    w.run("One\x0c"
          "Two");
    w.end();
    w.end();
    const Bytes metafile = blackMetafile();
    w.run(pictureBytes(0x88, metafile));
    w.paragraphs.push_back({w.text.size(), paragraph(0, 0x10)});
    // Three pixels by two, white but for the first.
    const Bytes bitmap = {0, 0, 3, 0, 2, 0, 2, 0, 1, 1};
    w.run(pictureBytes(0xe3, {0x60, 0, 0xe0, 0}, bitmap));
    w.paragraphs.push_back({w.text.size(), paragraph(0, 0x10)});
    Bytes object;
    for (const uint32_t v : {0x501u, 2u})
        add32(object, v);
    addString(object, "PBrush");
    addString(object, "");
    addString(object, "");
    add32(object, 3);
    add(object, {1, 2, 3});
    for (const uint32_t v : {0x501u, 5u})
        add32(object, v);
    addString(object, "METAFILEPICT");
    for (const uint32_t v : {0u, 0u, uint32_t(metafile.size() + 8), 0u, 0u})
        add32(object, v);
    add(object, metafile);
    w.run(pictureBytes(0xe4, object));
    w.paragraphs.push_back({w.text.size(), paragraph(0, 0x10)});
    w.run(pictureBytes(0xe4, {1, 2, 3}));
    w.paragraphs.push_back({w.text.size(), paragraph(0, 0x10)});

    // An object just after the same picture without a size: the object alone.
    for (const auto &[mode, data] : {std::pair{0x88, metafile}, std::pair{0xe4, object}}) {
        w.run(pictureBytes(uint16_t(mode), data));
        w.paragraphs.push_back({w.text.size(), paragraph(0, 0x10)});
    }

    const Bytes file = w.file();
    winwrite::Document d;
    CHECK(winwrite::isWriteFile(file) && !winwrite::readDocument(file, d));
    CHECK(d.textWidth == 7200 && d.fonts.size() == 2 && d.fonts[0].name == "Helv" &&
          d.fonts[1].family == winwrite::Font::Family::kRoman);
    if (d.paragraphs.size() != 10)
        return test::fail("the document should have 10 paragraphs");
    using Place = winwrite::Paragraph::Place;
    using Kind = winwrite::Picture::Kind;
    CHECK(d.paragraphs[0].place == Place::kHeader && d.paragraphs[0].runs.size() == 1);
    CHECK(d.paragraphs[1].place == Place::kFooter);
    const winwrite::Paragraph &p = d.paragraphs[2];
    CHECK(p.place == Place::kBody && p.align == winwrite::Paragraph::Align::kCentre && p.leftIndent == 720 &&
          p.firstIndent == -720 && p.lineSpacing == 480 && p.runs.size() == 3);
    CHECK(p.runs[0].text == "Bold" && p.runs[0].bold && !p.runs[0].italic && p.runs[0].halfPoints == 40);
    CHECK(p.runs[1].text == " <& \xc3\xa9\t" && p.runs[1].italic && p.runs[1].underline && p.runs[1].font == 1);
    CHECK(p.runs[2].raised == -6);
    CHECK(d.paragraphs[3].lineSpacing == 240 && d.paragraphs[4].runs.empty());
    CHECK(d.paragraphs[5].picture.kind == Kind::kMetafile && d.paragraphs[5].picture.data == metafile);
    CHECK(d.paragraphs[5].picture.width == 720 && d.paragraphs[5].picture.height == 2880);
    CHECK(d.paragraphs[6].picture.kind == Kind::kDib && d.paragraphs[6].picture.width == 720);
    CHECK(d.paragraphs[7].picture.kind == Kind::kMetafile && d.paragraphs[7].picture.data == metafile);
    CHECK(d.paragraphs[8].picture.kind == Kind::kUnknown);
    CHECK(d.paragraphs[9].picture.kind == Kind::kMetafile && d.paragraphs[9].leftIndent == 0);

    const std::string html = image::writeDocumentHtml(d, "A <title>");
    const auto has = [&](const std::string &s) { return html.find(s) != std::string::npos; };
    CHECK(has("<title>A &lt;title&gt;</title>") && has(" &lt;&amp; \xc3\xa9\t</span>"));
    CHECK(has("font-family:'Tms R', serif") && has("font-family:'Helv', Arial, sans-serif"));
    CHECK(has("One<span class=\"page\"></span>Two") && has("[A picture Reluva can't show]"));
    CHECK(html.find("Foot") > html.find("Two") && html.find("Top") < html.find("Bold"));
    size_t pictures = 0;
    for (size_t at = html.find("<img"); at != std::string::npos; at = html.find("<img", at + 1))
        ++pictures;
    CHECK(pictures == 4);

    // Cut anywhere, or with any byte changed, it's read or refused, never worse.
    for (size_t size = 0; size < file.size(); size += 7) {
        winwrite::Document cut;
        const Error e = winwrite::readDocument(std::span(file).first(size), cut);
        CHECK(e || size > 128 + w.text.size());
    }
    for (size_t at = 0; at < file.size(); ++at) {
        Bytes damaged = file;
        damaged[at] ^= 0xff;
        winwrite::Document read;
        if (!winwrite::readDocument(damaged, read) && at % 16 == 0)
            image::writeDocumentHtml(read, "");
    }
}

// A cabinet's files as one text, or why there are none.
std::string cabinet(std::span<const uint8_t> file, size_t maxSize = 1000) {
    std::vector<CabinetFile> files;
    if (const Error err = unpackCabinet(file, files, maxSize)) {
        CHECK(files.empty());
        return err.message;
    }
    std::string out;
    for (const CabinetFile &f : files)
        out += f.name + "=" + std::string(f.data.begin(), f.data.end()) + ";";
    return out;
}

void testCabinet() {
    const std::vector<std::pair<std::string, std::string>> files = {
        {"A\\one.txt", std::string(50, '1')}, {"empty", ""}, {"B\\two.txt", "the second"}};
    const std::string whole = "A/one.txt=" + std::string(50, '1') + ";empty=;B/two.txt=the second;";
    for (const uint16_t method : {0, 1})
        for (const bool reserve : {false, true})
            CHECK(cabinet(test::makeCabinet(files, {.method = method, .reserve = reserve})) == whole);

    Bytes file = test::makeCabinet(files);
    for (size_t size = 0; size < file.size(); ++size)
        CHECK(cabinet(std::span(file).first(size)).find("cabinet") != std::string::npos);
    CHECK(cabinet(file, 59) == "the cabinet is too large" && cabinet(file, 60) == whole);
    file.back() ^= 1;
    CHECK(cabinet(file) == "the cabinet is damaged or cut short");
    file = test::makeCabinet(files, {.checksums = false});
    file.back() ^= 1;
    CHECK(cabinet(file).ends_with("the secone;"));

    CHECK(cabinet(bytesOf(std::string(40, 'x'))) == "isn't a cabinet");
    CHECK(cabinet(test::makeCabinet(files, {.flags = 1})) == "the cabinet is one of several");
    CHECK(cabinet(test::makeCabinet(files, {.method = 3})).find("method") != std::string::npos);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.old_documents",
           {
               {"compressed files", [](const std::filesystem::path &) { testCompressed(); }},
               {"cabinets", [](const std::filesystem::path &) { testCabinet(); }},
               {"deflate blocks", [](const std::filesystem::path &) { testMoreInflate(); }},
               {"Write documents", [](const std::filesystem::path &) { testWrite(); }},
           });
