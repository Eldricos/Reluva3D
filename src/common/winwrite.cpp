// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/winwrite.h"

#include "common/bytes.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

namespace reluva::winwrite {

namespace {

constexpr size_t kPage = 128; // the file's own, not a printed one

// The header's words.
constexpr size_t kIdent = 0;
constexpr size_t kTool = 2;
constexpr size_t kTextEnd = 7;
constexpr size_t kParagraphs = 9;
constexpr size_t kFootnotes = 10;
constexpr size_t kSection = 11;
constexpr size_t kSectionTable = 12;
constexpr size_t kFonts = 14;
constexpr size_t kPages = 48;

constexpr uint16_t kIdentPlain = 0xbe31;
constexpr uint16_t kIdentObjects = 0xbe32;
constexpr uint16_t kToolWrite = 0xab00;

// A picture's first word: a bitmap's bits or an object, or else a
// metafile's mapping mode.
constexpr uint16_t kBitmapPicture = 0xe3;
constexpr uint16_t kObjectPicture = 0xe4;
constexpr size_t kPictureHeader = 40;

uint16_t word(std::span<const uint8_t> file, size_t i) {
    return readLE16(&file[i * 2]);
}

// A stretch of the text with one set of properties, laid over the defaults.
template<size_t N>
struct Stretch {
    size_t from = 0;
    size_t to = 0;
    std::array<uint8_t, N> properties{};
    int s16(size_t at) const { return int16_t(readLE16(&properties[at])); }
};
using Characters = Stretch<6>;
using ParagraphStretch = Stretch<79>;

constexpr std::array<uint8_t, 6> kPlainCharacters = {1, 0, 24};
constexpr std::array<uint8_t, 79> kPlainParagraph = {61, 0, 30, 0, 0, 0, 0, 0, 0, 0, 240};

// Pages `first` up to `end`: each covers the text from its first word's
// place on, by where each stretch ends and its properties in the page.
template<size_t N>
bool readStretches(std::span<const uint8_t> file, size_t first, size_t end, size_t textEnd,
                   const std::array<uint8_t, N> &defaults, std::vector<Stretch<N>> &out) {
    size_t at = kPage;
    for (size_t page = first; page < end && at < textEnd; ++page) {
        const std::span<const uint8_t> p = file.subspan(page * kPage, kPage);
        const size_t count = p[kPage - 1];
        constexpr size_t kTable = 4;
        constexpr size_t kEntry = 6;
        if (readLE32(&p[0]) != at || kTable + count * kEntry > kPage - 1)
            return false;
        for (size_t i = 0; i < count && at < textEnd; ++i) {
            const uint8_t *entry = &p[kTable + i * kEntry];
            Stretch<N> s;
            s.from = at;
            s.to = std::min<size_t>(readLE32(entry), textEnd);
            if (s.to <= s.from)
                return false;
            s.properties = defaults;
            if (const size_t offset = readLE16(entry + 4); offset != 0xffff) {
                const size_t start = kTable + offset;
                if (start >= kPage - 1 || start + 1 + p[start] > kPage - 1)
                    return false;
                std::copy_n(&p[start] + 1, std::min<size_t>(p[start], N), s.properties.begin());
            }
            at = s.to;
            out.push_back(s);
        }
    }
    return at >= textEnd;
}

void readFonts(std::span<const uint8_t> file, size_t page, std::vector<Font> &out) {
    size_t at = page * kPage;
    if (page == 0 || at + 2 > file.size())
        return;
    const size_t count = readLE16(&file[at]);
    at += 2;
    while (out.size() < count && at + 2 <= file.size()) {
        const size_t size = readLE16(&file[at]);
        if (size == 0)
            return;
        if (size == 0xffff) { // the rest are on the next page
            at = (at / kPage + 1) * kPage;
            continue;
        }
        if (at + 2 + size > file.size())
            return;
        Font font;
        const int family = file[at + 2] >> 4;
        font.family = family <= int(Font::Family::kDecorative) ? Font::Family(family) : Font::Family::kAny;
        const std::string_view name(reinterpret_cast<const char *>(&file[at + 2]) + 1, size - 1);
        font.name = text::windows1252ToUtf8(name.substr(0, name.find('\0')));
        out.push_back(font);
        at += 2 + size;
    }
}

int readTextWidth(std::span<const uint8_t> file) {
    constexpr int kUsual = 8640;
    const size_t page = word(file, kSection);
    if (page == word(file, kSectionTable) || (page + 1) * kPage > file.size())
        return kUsual;
    const uint8_t *section = &file[page * kPage];
    constexpr size_t kWidthAt = 15;
    const int width = section[0] > kWidthAt ? readLE16(section + kWidthAt) : 0;
    return width > 0 ? width : kUsual;
}

// Walks an object as OLE 1 saves one, for what shows it.
struct ObjectReader {
    std::span<const uint8_t> in;
    bool ok = true;

    uint32_t u32() {
        const std::span<const uint8_t> b = take(4);
        return ok ? readLE32(b.data()) : 0;
    }
    std::span<const uint8_t> take(size_t size) {
        if (size > in.size())
            ok = false;
        if (!ok)
            return {};
        const std::span<const uint8_t> b = in.first(size);
        in = in.subspan(size);
        return b;
    }
    std::string string() {
        const std::span<const uint8_t> b = take(u32());
        const std::string s(b.begin(), b.end());
        return s.substr(0, s.find('\0'));
    }
};

void readObject(std::span<const uint8_t> data, Picture &out) {
    ObjectReader r{data};
    constexpr uint32_t kLinked = 1;
    constexpr uint32_t kEmbedded = 2;
    r.u32(); // OLE's version
    const uint32_t form = r.u32();
    std::string format = r.string();
    if (form == kLinked || form == kEmbedded) {
        r.string(); // its topic and item
        r.string();
        if (form == kLinked) {
            r.string(); // its network name, and when to update it
            r.take(8);
        } else {
            r.take(r.u32()); // what its own program reads
        }
        r.take(8); // another version and form
        format = r.string();
    }
    r.take(8); // its size, which the picture's header has too
    std::span<const uint8_t> shown = r.take(r.u32());
    if (!r.ok)
        return;
    if (format == "METAFILEPICT" && shown.size() > 8) {
        out.kind = Picture::Kind::kMetafile;
        shown = shown.subspan(8); // the METAFILEPICT
    } else if (format == "DIB") {
        out.kind = Picture::Kind::kDib;
    } else {
        return;
    }
    out.data.assign(shown.begin(), shown.end());
}

// A bitmap of one bit a pixel as Windows keeps it in memory (rows of whole
// words, top first, 1 white), as a DIB. Others have the display's colours,
// which aren't in the file.
void readBitmap(const uint8_t *bitmap, std::span<const uint8_t> bits, Picture &out) {
    const size_t width = readLE16(bitmap + 2);
    const size_t height = readLE16(bitmap + 4);
    const size_t rowBytes = readLE16(bitmap + 6);
    if (bitmap[8] != 1 || bitmap[9] != 1 || !width || !height || width > 0x7fff || rowBytes * 8 < width ||
        rowBytes * height > bits.size())
        return;
    constexpr size_t kInfo = 40;
    constexpr size_t kColours = 8;
    const size_t dibRow = (width + 31) / 32 * 4;
    out.kind = Picture::Kind::kDib;
    out.data.assign(kInfo + kColours + dibRow * height, 0);
    uint8_t *info = out.data.data();
    writeLE32(info, kInfo);
    writeLE32(info + 4, uint32_t(width));
    writeLE32(info + 8, uint32_t(height));
    writeLE16(info + 12, 1);
    writeLE16(info + 14, 1);
    writeLE32(info + kInfo + 4, 0xffffff);
    for (size_t y = 0; y < height; ++y)
        std::copy_n(&bits[y * rowBytes], std::min(rowBytes, dibRow),
                    info + kInfo + kColours + (height - 1 - y) * dibRow);
}

// `unsized` if its header gives no size, and it isn't an object.
Picture readPicture(std::span<const uint8_t> bytes, Paragraph &paragraph, bool &unsized) {
    Picture out;
    if (bytes.size() < kPictureHeader)
        return out;
    const uint8_t *header = bytes.data();
    const uint16_t mode = readLE16(header);
    const bool object = mode == kObjectPicture;
    const size_t headerSize = readLE16(header + 30);
    size_t size = readLE32(header + (object ? 16 : 32));
    if (!object && size == 0)
        size = readLE16(header + 14); // where older files have it
    paragraph.leftIndent = readLE16(header + 8);
    out.width = readLE16(header + 10);
    out.height = readLE16(header + 12);
    unsized = !object && mode != kBitmapPicture && (!out.width || !out.height);
    if (unsized) { // the metafile's own, in hundredths of a millimetre
        const auto twips = [&](size_t at) { return std::max(0, int16_t(readLE16(header + at)) * 1440 / 2540); };
        out.width = twips(2);
        out.height = twips(4);
    }
    const auto scale = [&](int length, size_t at) {
        const int thousandths = readLE16(header + at);
        return thousandths ? int(int64_t(length) * thousandths / 1000) : length;
    };
    out.width = scale(out.width, 36);
    out.height = scale(out.height, 38);
    if (headerSize < kPictureHeader || headerSize > bytes.size() || size > bytes.size() - headerSize)
        return out;
    const std::span<const uint8_t> data = bytes.subspan(headerSize, size);
    if (object) {
        readObject(data, out);
    } else if (mode == kBitmapPicture) {
        readBitmap(header + 16, data, out);
    } else {
        out.kind = Picture::Kind::kMetafile;
        out.data.assign(data.begin(), data.end());
    }
    return out;
}

Run readRun(std::span<const uint8_t> bytes, const Characters &c) {
    Run run;
    run.bold = c.properties[1] & 1;
    run.italic = c.properties[1] & 2;
    run.font = c.properties[1] >> 2 | (c.properties[4] & 7) << 6;
    run.halfPoints = c.properties[2];
    run.underline = c.properties[3] & 1;
    run.raised = int8_t(c.properties[5]);
    // The page's number, which only a printed page has.
    constexpr int kPageNumber = 0x40;
    if (c.properties[3] & kPageNumber)
        return run;
    std::string s;
    for (const uint8_t b : bytes)
        if (b >= ' ' || b == '\t' || b == uint8_t(kPageBreak))
            s += char(b);
    run.text = text::windows1252ToUtf8(s);
    return run;
}

} // namespace

bool isWriteFile(std::span<const uint8_t> file) {
    if (file.size() < kPage)
        return false;
    const uint16_t ident = word(file, kIdent);
    return (ident == kIdentPlain || ident == kIdentObjects) && word(file, 1) == 0 && word(file, kTool) == kToolWrite &&
           word(file, kPages) != 0;
}

Error readDocument(std::span<const uint8_t> file, Document &out) {
    out = {};
    if (!isWriteFile(file))
        return Error::fail("Not a Windows Write document");
    const size_t textEnd = readLE32(&file[kTextEnd * 2]);
    const size_t characterPage = (textEnd + kPage - 1) / kPage;
    const size_t paragraphPage = word(file, kParagraphs);
    const size_t paragraphEnd = word(file, kFootnotes);
    if (textEnd < kPage || textEnd > file.size() || characterPage > paragraphPage || paragraphPage > paragraphEnd ||
        paragraphEnd * kPage > file.size())
        return Error::fail("The Write document is damaged or cut short");
    std::vector<Characters> characters;
    std::vector<ParagraphStretch> paragraphs;
    if (!readStretches(file, characterPage, paragraphPage, textEnd, kPlainCharacters, characters) ||
        !readStretches(file, paragraphPage, paragraphEnd, textEnd, kPlainParagraph, paragraphs))
        return Error::fail("The Write document's formatting is damaged");
    readFonts(file, word(file, kFonts), out.fonts);
    out.textWidth = readTextWidth(file);

    size_t c = 0;
    bool afterUnsized = false;
    for (const ParagraphStretch &stretch : paragraphs) {
        Paragraph p;
        p.align = Paragraph::Align(stretch.properties[1] & 3);
        p.rightIndent = stretch.s16(4);
        p.leftIndent = stretch.s16(6);
        p.firstIndent = stretch.s16(8);
        p.lineSpacing = stretch.s16(10);
        const uint8_t kind = stretch.properties[16];
        if (kind & 6)
            p.place = kind & 1 ? Paragraph::Place::kFooter : Paragraph::Place::kHeader;
        if (kind & 0x10) {
            p.isPicture = true;
            const std::span<const uint8_t> bytes = file.subspan(stretch.from, stretch.to - stretch.from);
            bool unsized = false;
            p.picture = readPicture(bytes, p, unsized);
            // In SimAnt's README each picture is there twice: without a size,
            // then as an object, which is the one Write shows.
            if (afterUnsized && p.picture.kind != Picture::Kind::kUnknown && readLE16(bytes.data()) == kObjectPicture)
                out.paragraphs.pop_back();
            afterUnsized = unsized;
        } else {
            afterUnsized = false;
            while (c < characters.size() && characters[c].to <= stretch.from)
                ++c;
            for (size_t i = c; i < characters.size() && characters[i].from < stretch.to; ++i) {
                const size_t from = std::max(characters[i].from, stretch.from);
                const size_t to = std::min(characters[i].to, stretch.to);
                Run run = readRun(file.subspan(from, to - from), characters[i]);
                if (!run.text.empty())
                    p.runs.push_back(std::move(run));
            }
        }
        out.paragraphs.push_back(std::move(p));
    }
    return Error::success();
}

} // namespace reluva::winwrite
