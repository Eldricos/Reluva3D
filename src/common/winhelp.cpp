// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/winhelp.h"

#include "common/text.h"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <span>

namespace reluva::winhelp {

namespace {

constexpr uint32_t kMagic = 0x00035F3F;
constexpr uint16_t kTreeMagic = 0x293B;
constexpr uint16_t kSystemMagic = 0x036C;
constexpr size_t kFileHeader = 9;
constexpr size_t kTreeHeader = 38;
constexpr size_t kLinkHeader = 21;
constexpr size_t kBlockHeader = 12;
constexpr uint32_t kBlockPlaces = 0x4000; // the places in a topic block, however long it is
constexpr int kNamedPictures = 0x10000;   // where the numbers of the pictures with names start
constexpr uint16_t kLastOldMinor = 16;    // |SYSTEM's minor version, of Windows 3.0's help and before
enum : uint8_t { kOldDisplay = 0x01, kTopicHeader = 0x02, kDisplay = 0x20, kTable = 0x23 };

uint16_t le16(const uint8_t *p) {
    return uint16_t(p[0] | p[1] << 8);
}
uint32_t le32(const uint8_t *p) {
    return uint32_t(p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24);
}

// A run of bytes read from the front, every read checked.
struct Reader {
    const uint8_t *p;
    const uint8_t *end;
    bool bad = false;
    bool has(size_t n) {
        if (size_t(end - p) < n)
            bad = true;
        return !bad;
    }
    uint8_t u8() { return has(1) ? *p++ : 0; }
    uint16_t u16() {
        if (!has(2))
            return 0;
        p += 2;
        return le16(p - 2);
    }
    uint32_t u32() {
        if (!has(4))
            return 0;
        p += 4;
        return le32(p - 4);
    }
    void skip(size_t n) {
        if (has(n))
            p += n;
    }
    bool atEnd() const { return p >= end; }
    // The compressed numbers: the lowest bit says the long form.
    uint32_t word() { return has(1) && (*p & 1) ? u16() >> 1 : u8() >> 1u; }
    int32_t shortInt() { return has(1) && (*p & 1) ? int32_t(u16() >> 1) - 0x4000 : int32_t(u8() >> 1) - 0x40; }
    uint32_t longWord() { return has(1) && (*p & 1) ? u32() >> 1 : u16() >> 1u; }
    int32_t longInt() { return has(1) && (*p & 1) ? int32_t(u32() >> 1) - 0x40000000 : int32_t(u16() >> 1) - 0x4000; }
};

// The file's own little file system: its directory, a B+ tree of names.
struct HelpFile {
    const std::vector<uint8_t> &data;
    std::map<std::string, std::pair<size_t, size_t>> files; // name: start and size of its contents

    bool body(size_t at, size_t &start, size_t &size) const {
        if (at + kFileHeader > data.size())
            return false;
        const uint32_t used = le32(&data[at + 4]);
        start = at + kFileHeader;
        size = used;
        return start + size <= data.size();
    }
    bool get(const std::string &name, const uint8_t *&p, size_t &size) const {
        auto it = files.find(name);
        if (it == files.end())
            return false;
        p = data.data() + it->second.first;
        size = it->second.second;
        return true;
    }
};

// Each leaf of a B+ tree in turn: f(entries, count, end).
template<typename F>
bool forEachLeaf(const uint8_t *tree, size_t size, F &&f) {
    if (size < kTreeHeader || le16(tree) != kTreeMagic)
        return false;
    const uint16_t pageSize = le16(tree + 4);
    if (pageSize < 8)
        return false;
    const int16_t root = int16_t(le16(tree + 26));
    const int16_t levels = int16_t(le16(tree + 32));
    const uint8_t *pages = tree + kTreeHeader;
    const size_t pageCount = pageSize ? (size - kTreeHeader) / pageSize : 0;
    auto page = [&](int16_t n) -> const uint8_t * {
        return n >= 0 && size_t(n) < pageCount ? pages + size_t(n) * pageSize : nullptr;
    };
    // Down the leftmost branch (an index page's first child is its
    // "previous page"), then along the leaves.
    int16_t n = root;
    for (int16_t level = 1; level < levels; ++level) {
        const uint8_t *p = page(n);
        if (!p)
            return false;
        n = int16_t(le16(p + 4));
    }
    for (size_t guard = 0; n != -1 && guard <= pageCount; ++guard) {
        const uint8_t *p = page(n);
        if (!p)
            return false;
        f(p + 8, int16_t(le16(p + 2)), p + pageSize);
        n = int16_t(le16(p + 6));
    }
    return true;
}

// The phrases the text is packed with: Hall compression's (|PhrIndex,
// |PhrImage), or those of Windows 3.0 and 3.1 (|Phrases).
struct Phrases {
    std::vector<std::string> list;
    bool old = false; // |Phrases'

    // |Phrases: how many, a word not known (0x100), if they're packed their
    // letters' size unpacked (32-bit), where each starts (from the first of
    // these) and where the last ends, then their letters.
    Error loadOld(const HelpFile &help, bool packed) {
        old = true;
        const uint8_t *data = nullptr;
        size_t size = 0;
        if (!help.get("|Phrases", data, size))
            return Error::success(); // none: the text isn't compressed
        const size_t header = packed ? 8 : 4;
        const size_t entries = size < header ? 0 : le16(data);
        const size_t table = (entries + 1) * 2;
        if (size < header + table)
            return Error::fail("|Phrases is too short");
        const uint8_t *offsets = data + header;
        const uint8_t *letters = offsets + table;
        const size_t left = size - header - table;
        const std::vector<uint8_t> text =
            packed ? decompressLz77(letters, left) : std::vector<uint8_t>(letters, letters + left);
        for (size_t i = 0; i < entries; ++i) {
            const size_t from = le16(offsets + i * 2);
            const size_t to = le16(offsets + i * 2 + 2);
            if (from < table || from > to || to - table > text.size())
                return Error::fail("|Phrases runs out");
            list.emplace_back(text.begin() + ptrdiff_t(from - table), text.begin() + ptrdiff_t(to - table));
        }
        return Error::success();
    }

    Error load(const HelpFile &help) {
        const uint8_t *index = nullptr;
        const uint8_t *image = nullptr;
        size_t indexSize = 0;
        size_t imageSize = 0;
        if (!help.get("|PhrIndex", index, indexSize) || !help.get("|PhrImage", image, imageSize))
            return loadOld(help, true);
        if (indexSize < 28)
            return Error::fail("|PhrIndex is too short");
        const uint32_t entries = le32(index + 4);
        const uint32_t unpacked = le32(index + 12);
        const uint32_t packed = le32(index + 16);
        const int bits = le16(index + 24) & 0xF;
        // The phrases' lengths, in a stream of bits read from 32-bit words,
        // lowest bit first.
        Reader r{index + 28, index + indexSize};
        uint32_t mask = 0;
        uint32_t value = 0;
        auto bit = [&] {
            mask <<= 1;
            if (!mask) {
                value = r.u32();
                mask = 1;
            }
            return (value & mask) != 0;
        };
        std::vector<uint64_t> offsets{0};
        for (uint32_t i = 0; i < entries && !r.bad; ++i) {
            uint64_t n = 1;
            while (bit() && !r.bad)
                n += 1u << bits;
            for (int b = 0; b < std::max(bits, 1) && b < 5; ++b)
                if (bit())
                    n += 1u << b;
            offsets.push_back(offsets.back() + n);
        }
        if (r.bad)
            return Error::fail("|PhrIndex runs out");
        std::vector<uint8_t> text =
            unpacked == packed ? std::vector<uint8_t>(image, image + imageSize) : decompressLz77(image, imageSize);
        if (offsets.back() > text.size())
            return Error::fail("|PhrImage is shorter than |PhrIndex says");
        for (uint32_t i = 0; i < entries; ++i)
            list.emplace_back(text.begin() + ptrdiff_t(offsets[i]), text.begin() + ptrdiff_t(offsets[i + 1]));
        return Error::success();
    }

    // |Phrases': a byte from 1 to 15 starts a phrase's number, doubled,
    // plus 1 if there's a space after it.
    std::string expandOld(const uint8_t *p, size_t n) const {
        std::string out;
        for (size_t i = 0; i < n; ++i) {
            const uint8_t c = p[i];
            if (c < 1 || c > 15) {
                out += char(c);
                continue;
            }
            if (++i == n)
                break;
            const size_t number = size_t(c - 1) * 256 + p[i];
            if (number / 2 < list.size())
                out += list[number / 2];
            if (number & 1)
                out += ' ';
        }
        return out;
    }

    std::string expand(const uint8_t *p, size_t n) const {
        if (old)
            return expandOld(p, n);
        std::string out;
        auto phrase = [&](size_t i) {
            if (i < list.size())
                out += list[i];
        };
        for (size_t i = 0; i < n;) {
            const uint8_t c = p[i++];
            if ((c & 1) == 0) {
                phrase(c / 2);
            } else if ((c & 3) == 1) {
                if (i < n)
                    phrase(128 + size_t(c / 4) * 256 + p[i++]);
            } else if ((c & 7) == 3) {
                const size_t count = std::min<size_t>(c / 8 + 1, n - i);
                out.append(reinterpret_cast<const char *>(p + i), count);
                i += count;
            } else if ((c & 15) == 7) {
                out.append(c / 16 + 1, ' ');
            } else {
                out.append(c / 16 + 1, '\0');
            }
        }
        return out;
    }
};

std::string decodeText(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        switch (c) {
        case 0x91:
        case 0x92:
            out += '\'';
            break;
        case 0x93:
        case 0x94:
            out += '"';
            break;
        case 0x95:
            out += '*';
            break;
        case 0x96:
        case 0x97:
            out += '-';
            break;
        case 0x85:
            out += "...";
            break;
        case 0x99:
            out += "(TM)";
            break;
        case 0xA0:
            out += ' ';
            break;
        case 0xB7:
            out += '*';
            break; // a list's bullet (in the Symbol font)
        case 0xA9:
            out += "(C)";
            break;
        case 0xAE:
            out += "(R)";
            break;
        default:
            out += char(c);
        }
    }
    return text::windows1252ToUtf8(out);
}

// A paragraph's layout, skipped.
void skipParagraph(Reader &r) {
    r.skip(4);
    const uint16_t bits = r.u16();
    if (bits & 0x0001)
        r.longWord();
    for (uint16_t m : {0x0002, 0x0004, 0x0008, 0x0010, 0x0020, 0x0040})
        if (bits & m)
            r.shortInt();
    if (bits & 0x0100)
        r.skip(3); // a border
    if (bits & 0x0200) {
        const int32_t tabs = r.shortInt();
        for (int32_t i = 0; i < tabs && !r.bad; ++i)
            if (r.word() & 0x4000)
                r.word();
    }
}

// What a text record refers to.
struct References {
    // The topic a link goes to, or -1.
    std::function<int(uint32_t hash)> byHash;     // of its context's name
    std::function<int(uint32_t number)> byNumber; // Windows 3.0's
    std::function<int(std::string_view)> byName;  // the number of a picture with a name, or -1
    std::set<int> symbolFonts;                    // whose letters aren't Windows' own
};

// The bitmap that a window in the text shows, by what it's told: the DLL that
// draws it, the kind of window, and what that kind takes, a file's name first.
std::string windowPicture(std::string_view told) {
    constexpr std::string_view kStops = ",`'! \"";
    while (!told.empty()) {
        const std::string_view word = told.substr(0, told.find_first_of(kStops));
        if (text::hasSuffixIgnoreCase(word, ".bmp") || text::hasSuffixIgnoreCase(word, ".dib"))
            return std::string(word);
        told.remove_prefix(std::min(word.size() + 1, told.size()));
    }
    return "";
}

// A text record's words: LinkData2's strings, each followed by the next of
// LinkData1's commands (a paragraph's end, a tab, a picture...).
std::string recordText(uint8_t type, const uint8_t *ld1, size_t n1, const std::string &ld2,
                       const References &references) {
    Reader r{ld1, ld1 + n1};
    r.longWord(); // the topic's size so far
    if (type != kOldDisplay)
        r.word(); // and this record's text's
    if (type == kTable) {
        const uint8_t columns = r.u8();
        const uint8_t tableType = r.u8();
        if (tableType == 0 || tableType == 2)
            r.skip(2); // its least width
        r.skip(size_t(columns) * 4);
    }
    std::string out;
    bool inLink = false;
    bool symbols = false; // the font is one of symbols
    size_t at = 0;        // in ld2
    auto nextString = [&] {
        if (at > ld2.size())
            return;
        const size_t end = std::min(ld2.find('\0', at), ld2.size());
        std::string piece = ld2.substr(at, end - at);
        if (symbols) // its long line, used as a dash
            std::replace(piece.begin(), piece.end(), '\xBE', '\x97');
        out += piece;
        at = end + 1;
    };
    while (!r.bad) {
        if (type == kTable) {
            // Each cell: its column (-1 ends the row), three bytes not
            // known, then a paragraph as any other.
            const int16_t column = int16_t(r.u16());
            if (column == -1 || r.bad)
                break;
            r.skip(3);
            if (column > 0)
                out += '\t';
        }
        skipParagraph(r);
        for (bool more = true; more && !r.bad;) {
            nextString();
            if (r.atEnd())
                return out;
            const uint8_t c = r.u8();
            switch (c) {
            case 0xFF:
                more = false;
                break;
            case 0x20:
                r.skip(4);
                break;
            case 0x21:
                r.skip(2);
                break;
            case 0x80:
                symbols = references.symbolFonts.contains(r.u16());
                break;
            case 0x81:
                out += '\n';
                break;
            case 0x82:
                out += type == kTable ? " " : "\n\n";
                break;
            case 0x83:
                out += '\t';
                break;
            case 0x86:
            case 0x87:
            case 0x88: { // a picture, or a window in the text
                // Kind 0x03 a picture, 0x22 one with hot spots (their
                // count first); its data a type (0: from the file's |bm
                // pictures) and the picture's number. Kind 0x05 a window
                // a program draws in.
                const uint8_t kind = r.u8();
                const int32_t size = r.longInt();
                if (kind == 0x22)
                    r.word();
                if (size < 0) {
                    r.bad = true;
                } else if ((kind == 0x03 || kind == 0x22) && size >= 4) {
                    const uint16_t from = r.u16();
                    const uint16_t number = r.u16();
                    r.skip(size_t(size) - 4);
                    if (from == 0)
                        out += "\n" + std::string(1, kPictureMark) + std::to_string(number) + kPictureMark + "\n";
                } else if (kind == 0x05 && size >= 6 && r.has(size_t(size))) {
                    const std::string_view told(reinterpret_cast<const char *>(r.p) + 6, size_t(size) - 6);
                    const std::string name = windowPicture(told.substr(0, told.find('\0')));
                    const int number = name.empty() ? -1 : references.byName(name);
                    if (number >= 0)
                        out += "\n" + std::string(1, kPictureMark) + std::to_string(number) + kPictureMark + "\n";
                    else if (!name.empty())
                        out += "\n[Picture]\n";
                    r.skip(size_t(size));
                } else {
                    r.skip(size_t(size));
                }
                break;
            }
            case 0x89: // a hot spot's end
                if (inLink)
                    out += kLinkEnd;
                inLink = false;
                break;
            case 0x8B:
                out += ' ';
                break;
            case 0x8C:
                out += '-';
                break;
            case 0xC8:
            case 0xCC:
                r.skip(r.u16());
                break; // a macro
            case 0xE0: // a pop-up or a jump of Windows 3.0's: the topic's number
            case 0xE1:
            case 0xE2:
            case 0xE3:
            case 0xE6:
            case 0xE7: { // a pop-up or a jump: the hash of the topic's context name
                const uint32_t to = r.u32();
                const int target = c <= 0xE1 ? references.byNumber(to) : references.byHash(to);
                if (target >= 0 && !inLink) {
                    out += std::string(1, kLinkMark) + std::to_string(target) + kLinkMark;
                    inLink = true;
                }
                break;
            }
            case 0xEA:
            case 0xEB:
            case 0xEE:
            case 0xEF:
                r.skip(r.u16());
                break; // to another file
            default:
                r.bad = true;
                break; // not known: the rest is lost
            }
        }
        if (type != kTable)
            break;
    }
    if (inLink)
        out += kLinkEnd;
    return type == kTable ? out + "\n\n" : out;
}

// Tidied: lines without trailing spaces, at most one blank line between.
std::string tidy(const std::string &s) {
    std::string out;
    size_t blank = 0;
    for (size_t at = 0; at <= s.size();) {
        size_t end = s.find('\n', at);
        if (end == std::string::npos)
            end = s.size();
        std::string line = s.substr(at, end - at);
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t'))
            line.pop_back();
        if (line.empty()) {
            ++blank;
        } else {
            if (!out.empty())
                out += blank ? "\n\n" : "\n";
            out += line;
            blank = 0;
        }
        at = end + 1;
    }
    return out;
}

} // namespace

std::vector<uint8_t> decompressLz77(const uint8_t *data, size_t size) {
    // Eight items after each flag byte, lowest bit first: a 0 a byte as it
    // is, a 1 a 16-bit word: (length - 3) in its top 4 bits, (distance - 1)
    // back in the rest.
    std::vector<uint8_t> out;
    for (size_t i = 0; i < size;) {
        const uint8_t flags = data[i++];
        for (int b = 0; b < 8 && i < size; ++b) {
            if (flags & (1 << b)) {
                if (i + 2 > size)
                    return out;
                const uint16_t w = le16(data + i);
                i += 2;
                const size_t length = (w >> 12) + 3;
                const size_t distance = (w & 0x0FFF) + 1u;
                if (distance > out.size())
                    return out;
                for (size_t k = 0; k < length; ++k)
                    out.push_back(out[out.size() - distance]);
            } else {
                out.push_back(data[i++]);
            }
        }
    }
    return out;
}

Error openHelp(const std::vector<uint8_t> &file, HelpFile &help) {
    if (file.size() < 16 || le32(file.data()) != kMagic)
        return Error::fail("not a Windows Help file");
    size_t dirStart = 0;
    size_t dirSize = 0;
    if (!help.body(le32(&file[4]), dirStart, dirSize))
        return Error::fail("its directory is past its end");
    const bool listed = forEachLeaf(file.data() + dirStart, dirSize, [&](const uint8_t *p, int n, const uint8_t *end) {
        for (int i = 0; i < n && p < end; ++i) {
            const uint8_t *zero = static_cast<const uint8_t *>(std::memchr(p, 0, size_t(end - p)));
            if (!zero || end - zero < 5)
                return;
            const std::string name(reinterpret_cast<const char *>(p), size_t(zero - p));
            size_t start = 0;
            size_t size = 0;
            if (help.body(le32(zero + 1), start, size))
                help.files[name] = {start, size};
            p = zero + 5;
        }
    });
    if (!listed)
        return Error::fail("its directory can't be read");
    return Error::success();
}

namespace {

uint32_t contextHash(std::string_view name) {
    uint32_t hash = 0;
    for (unsigned char c : name) {
        int code = 0;
        if (c >= 'A' && c <= 'Z')
            code = c - 'A' + 17;
        else if (c >= 'a' && c <= 'z')
            code = c - 'a' + 17;
        else if (c >= '1' && c <= '9')
            code = c - '0';
        else if (c == '0')
            code = 10;
        else if (c == '.')
            code = 12;
        else if (c == '_')
            code = 13;
        else
            return 0;
        hash = hash * 43 + uint32_t(code);
    }
    return hash;
}

void readContents(std::string_view contents, const auto &linkTarget, Navigation &navigation) {
    while (!contents.empty()) {
        const size_t end = contents.find('\n');
        const std::string line = text::trim(contents.substr(0, end));
        contents.remove_prefix(end == std::string_view::npos ? contents.size() : end + 1);
        int depth = 0;
        const auto [after, error] = std::from_chars(line.data(), line.data() + line.size(), depth);
        if (error != std::errc() || depth < 1 || depth > 9 || after == line.data() + line.size() || *after != ' ')
            continue;
        const std::string_view entry(after + 1, line.data() + line.size());
        const size_t equals = entry.find('=');
        const std::string label = decodeText(text::trim(entry.substr(0, equals)));
        if (label.empty())
            continue;
        if (equals == std::string_view::npos) {
            navigation.contents.push_back({depth, label, -1});
        } else {
            const std::string name = text::trim(entry.substr(equals + 1));
            const int topic = linkTarget(contextHash(name));
            if (topic >= 0)
                navigation.contents.push_back({depth, label, topic});
        }
    }
}

void readKeywords(const HelpFile &help, const auto &topicAt, Navigation &navigation) {
    const uint8_t *tree = nullptr;
    const uint8_t *data = nullptr;
    size_t treeSize = 0;
    size_t dataSize = 0;
    if ((!help.get("|KWBTREE", tree, treeSize) || !help.get("|KWDATA", data, dataSize)) &&
        (!help.get("|0KWBTREE", tree, treeSize) || !help.get("|0KWDATA", data, dataSize)))
        return;
    forEachLeaf(tree, treeSize, [&](const uint8_t *p, int count, const uint8_t *end) {
        for (int i = 0; i < count && p < end; ++i) {
            const auto *zero = static_cast<const uint8_t *>(std::memchr(p, 0, size_t(end - p)));
            if (!zero || end - zero < 7)
                break;
            Navigation::Keyword keyword;
            keyword.label = decodeText(std::string_view(reinterpret_cast<const char *>(p), size_t(zero - p)));
            const size_t matches = le16(zero + 1);
            const size_t offset = le32(zero + 3);
            p = zero + 7;
            if (keyword.label.empty() || offset > dataSize || matches > (dataSize - offset) / 4)
                continue;
            for (size_t match = 0; match < matches; ++match) {
                const uint32_t target = le32(data + offset + match * 4);
                const int topic = target == 0xffffffff ? -1 : topicAt(target);
                if (topic >= 0 &&
                    std::find(keyword.topics.begin(), keyword.topics.end(), topic) == keyword.topics.end())
                    keyword.topics.push_back(topic);
            }
            if (!keyword.topics.empty())
                navigation.keywords.push_back(std::move(keyword));
        }
    });
}

// A heading of a Viewer book, whose topics are whole chapters.
struct Heading {
    uint32_t offset = 0;
    int depth = 1;
    std::string label;
};

// A Viewer book's headings in the text's order: each level is a keyword index
// of its own, from 1 on (0 is the index the reader is shown).
std::vector<Heading> readHeadings(const HelpFile &help) {
    std::vector<Heading> out;
    for (int depth = 1; depth <= 9; ++depth) {
        const std::string name = "|" + std::to_string(depth);
        const uint8_t *tree = nullptr;
        const uint8_t *data = nullptr;
        size_t treeSize = 0;
        size_t dataSize = 0;
        if (!help.get(name + "KWBTREE", tree, treeSize) || !help.get(name + "KWDATA", data, dataSize))
            break;
        forEachLeaf(tree, treeSize, [&](const uint8_t *p, int count, const uint8_t *end) {
            for (int i = 0; i < count && p < end; ++i) {
                const auto *zero = static_cast<const uint8_t *>(std::memchr(p, 0, size_t(end - p)));
                if (!zero || end - zero < 7)
                    break;
                const std::string label =
                    decodeText(std::string_view(reinterpret_cast<const char *>(p), size_t(zero - p)));
                const size_t places = le16(zero + 1);
                const size_t at = le32(zero + 3);
                p = zero + 7;
                for (size_t k = 0; k < places && at <= dataSize && (dataSize - at) / 4 > k; ++k)
                    out.push_back({le32(data + at + k * 4), depth, label});
            }
        });
    }
    std::stable_sort(out.begin(), out.end(), [](const Heading &a, const Heading &b) {
        return a.offset != b.offset ? a.offset < b.offset : a.depth < b.depth;
    });
    return out;
}

// The numbers of the Symbol fonts in |FONT: how many names and fonts, where
// each start, the names, each as long as the others, and the fonts. Only the
// help compiler 3's form, of 11 bytes a font.
std::set<int> readSymbolFonts(const HelpFile &help) {
    constexpr size_t kHeader = 8;
    constexpr size_t kFontSize = 11;
    constexpr size_t kNameAt = 3; // in a font: its name's number
    std::set<int> out;
    const uint8_t *data = nullptr;
    size_t size = 0;
    if (!help.get("|FONT", data, size) || size < kHeader)
        return out;
    const size_t names = le16(data);
    const size_t fonts = le16(data + 2);
    const size_t namesAt = le16(data + 4);
    const size_t fontsAt = le16(data + 6);
    if (namesAt != kHeader || names == 0 || fontsAt < namesAt || fontsAt > size)
        return out;
    const size_t nameSize = (fontsAt - namesAt) / names;
    for (size_t i = 0; i < fonts && fontsAt + (i + 1) * kFontSize <= size; ++i) {
        const size_t name = data[fontsAt + i * kFontSize + kNameAt];
        if (name >= names)
            continue;
        const std::string_view text(reinterpret_cast<const char *>(data + namesAt + name * nameSize), nameSize);
        if (text.substr(0, text.find('\0')) == "Symbol")
            out.insert(int(i));
    }
    return out;
}

// The contents' topic offset, from |SYSTEM's records after its header (a type
// and a size, 16-bit each, and the data): the first topic's if none says.
uint32_t contentsOffset(std::span<const uint8_t> system) {
    constexpr size_t kSystemHeader = 12;
    constexpr uint16_t kContentsRecord = 3;
    for (size_t at = kSystemHeader; at + 4 <= system.size();) {
        const uint16_t type = le16(&system[at]);
        const size_t size = le16(&system[at + 2]);
        at += 4;
        if (type == kContentsRecord && size >= 4 && at + 4 <= system.size())
            return le32(&system[at]);
        at += size;
    }
    return 0;
}

// |CTXOMAP: how many, then each one's number and its topic's offset.
void readContexts(const HelpFile &help, const auto &topicAt, Navigation &navigation) {
    const uint8_t *data = nullptr;
    size_t size = 0;
    if (!help.get("|CTXOMAP", data, size))
        return;
    Reader r{data, data + size};
    for (int count = r.u16(); count > 0; --count) {
        const uint32_t number = r.u32();
        const int topic = topicAt(r.u32());
        if (r.bad)
            return;
        if (topic >= 0)
            navigation.contexts[number] = topic;
    }
}

} // namespace

Error readHelp(const std::vector<uint8_t> &file, std::vector<Topic> &out, Navigation *navigation,
               std::string_view contents) {
    out.clear();
    if (navigation)
        *navigation = {};
    HelpFile help{file, {}};
    if (Error err = openHelp(file, help))
        return err;

    // The links: a jump names its topic by the hash of a context name;
    // |CONTEXT gives the hash's topic offset (a B+ tree of a 32-bit hash
    // and offset), |TTLBTREE each topic's offset in order (an offset and
    // the topic's title).
    std::map<uint32_t, uint32_t> contexts;
    std::vector<uint32_t> topicOffsets;
    if (const uint8_t *tree = nullptr; true) {
        size_t size = 0;
        if (help.get("|CONTEXT", tree, size))
            forEachLeaf(tree, size, [&](const uint8_t *p, int n, const uint8_t *end) {
                for (int i = 0; i < n && end - p >= 8; ++i, p += 8)
                    contexts[le32(p)] = le32(p + 4);
            });
        if (help.get("|TTLBTREE", tree, size))
            forEachLeaf(tree, size, [&](const uint8_t *p, int n, const uint8_t *end) {
                for (int i = 0; i < n && end - p >= 5; ++i) {
                    topicOffsets.push_back(le32(p));
                    const uint8_t *zero = static_cast<const uint8_t *>(std::memchr(p + 4, 0, size_t(end - p - 4)));
                    if (!zero)
                        return;
                    p = zero + 1;
                }
            });
    }
    // A Viewer book's are chapters: each heading in one starts a topic here.
    const std::vector<Heading> headings = readHeadings(help);
    const std::set<uint32_t> chapters(topicOffsets.begin(), topicOffsets.end());
    std::map<uint32_t, std::string> cuts; // where, and the heading
    for (const Heading &h : headings)
        if (!chapters.contains(h.offset) && cuts.emplace(h.offset, h.label).second)
            topicOffsets.push_back(h.offset);
    std::stable_sort(topicOffsets.begin(), topicOffsets.end());
    // The topic a hash names: the last to start at or before its offset.
    const auto topicAt = [&](uint32_t offset) {
        const auto after = std::upper_bound(topicOffsets.begin(), topicOffsets.end(), offset);
        return after == topicOffsets.begin() ? -1 : int(after - topicOffsets.begin()) - 1;
    };
    const auto linkTarget = [&](uint32_t hash) {
        const auto it = contexts.find(hash);
        return it == contexts.end() ? -1 : topicAt(it->second);
    };
    // Windows 3.0's links give a place in |TOMAP, the topics' offsets; 0 isn't a topic's.
    const auto numberedTopic = [&](uint32_t number) {
        const uint8_t *map = nullptr;
        size_t size = 0;
        if (!help.get("|TOMAP", map, size) || number >= size / 4)
            return -1;
        const uint32_t offset = le32(map + size_t(number) * 4);
        return offset ? topicAt(offset) : -1;
    };
    const auto namedPicture = [&](std::string_view name) {
        const auto it =
            std::ranges::find_if(help.files, [&](const auto &f) { return text::equalsIgnoreCase(f.first, name); });
        return it == help.files.end() ? -1 : kNamedPictures + int(std::distance(help.files.begin(), it));
    };
    const References references{linkTarget, numberedTopic, namedPicture, readSymbolFonts(help)};

    // |SYSTEM: the version, and whether the topics are compressed.
    const uint8_t *system = nullptr;
    size_t systemSize = 0;
    if (!help.get("|SYSTEM", system, systemSize) || systemSize < 12 || le16(system) != kSystemMagic)
        return Error::fail("no |SYSTEM");
    const uint16_t minor = le16(system + 2);
    const uint16_t flags = le16(system + 10);
    const bool old = minor <= kLastOldMinor;
    const bool compressed = !old && (flags == 4 || flags == 8);
    const size_t blockSize = old || flags == 8 ? 2048 : 4096;
    Phrases phrases;
    if (Error err = old ? phrases.loadOld(help, false) : phrases.load(help))
        return err;

    // |TOPIC: blocks, each a header and (compressed) records. A record's
    // place is its block's number times 0x4000 plus its offset in the
    // unpacked block, header counted, also in a file that isn't compressed.
    const uint8_t *topic = nullptr;
    size_t topicSize = 0;
    if (!help.get("|TOPIC", topic, topicSize) || topicSize < kBlockHeader)
        return Error::fail("no |TOPIC");
    std::vector<uint8_t> stream;
    std::vector<size_t> starts;
    for (size_t at = 0; at + kBlockHeader <= topicSize; at += blockSize) {
        const size_t n = std::min(blockSize, topicSize - at) - kBlockHeader;
        starts.push_back(stream.size());
        if (compressed) {
            const std::vector<uint8_t> unpacked = decompressLz77(topic + at + kBlockHeader, n);
            stream.insert(stream.end(), unpacked.begin(), unpacked.end());
        } else {
            stream.insert(stream.end(), topic + at + kBlockHeader, topic + at + kBlockHeader + n);
        }
    }
    const uint32_t perBlock = old ? uint32_t(blockSize) : kBlockPlaces;
    auto offsetOf = [&](uint32_t pos, size_t &at) {
        const size_t block = pos / perBlock;
        const size_t offset = pos % perBlock;
        if (block >= starts.size() || offset < kBlockHeader)
            return false;
        at = starts[block] + offset - kBlockHeader;
        return at + kLinkHeader <= stream.size();
    };

    // Each record in turn: f(its place, type, LinkData1, LinkData2 packed, LinkData2's size unpacked).
    const auto forEachRecord = [&](const auto &f) {
        uint32_t pos = le32(topic + 4);
        for (size_t guard = 0; pos != 0xFFFFFFFF && guard < 1000000; ++guard) {
            size_t at = 0;
            if (!offsetOf(pos, at))
                break;
            const std::span link = std::span(stream).subspan(at);
            const uint32_t size = le32(link.data());
            const uint32_t length1 = le32(&link[16]);
            if (length1 < kLinkHeader || length1 > size || size > link.size())
                break;
            f(pos, link[20], link.subspan(kLinkHeader, length1 - kLinkHeader), link.subspan(length1, size - length1),
              le32(&link[4]));
            // The next record's place, or in Windows 3.0's how far on it is.
            const uint32_t next = le32(&link[12]);
            const uint32_t to = old && next <= topicSize - pos ? pos + next : next;
            if (to <= pos)
                break;
            pos = to;
        }
    };
    if (old) { // its |TTLBTREE leaves out topics without a title
        topicOffsets.clear();
        forEachRecord([&](uint32_t pos, uint8_t type, auto &&...) {
            if (type == kTopicHeader)
                topicOffsets.push_back(pos);
        });
    }

    // Where the text has got to, as topic offsets count it: the block a record
    // starts in times 0x8000, and the letters of the block's records before it.
    uint32_t block = 0xFFFFFFFF;
    uint32_t letters = 0;
    auto cut = cuts.begin();
    int32_t scrollFrom = -1; // the topic's records before this are its non-scrolling top
    forEachRecord([&](uint32_t pos, uint8_t type, std::span<const uint8_t> ld1, std::span<const uint8_t> packed,
                      uint32_t length2) {
        const std::string ld2 =
            length2 > packed.size() && !phrases.list.empty()
                ? phrases.expand(packed.data(), packed.size())
                : std::string(packed.begin(),
                              packed.begin() + std::ptrdiff_t(std::min<size_t>(packed.size(), length2)));
        if (type == kTopicHeader) {
            Topic t;
            t.title = decodeText(std::string_view(ld2).substr(0, ld2.find('\0')));
            out.push_back(std::move(t));
            const int32_t nonScroll = ld1.size() >= 24 ? int32_t(le32(&ld1[16])) : -1;
            scrollFrom = nonScroll != -1 ? int32_t(le32(&ld1[20])) : -1;
        } else if ((type == kDisplay || type == kTable || type == kOldDisplay) && !out.empty()) {
            if (cut != cuts.end()) {
                if (pos / kBlockPlaces != block) {
                    block = pos / kBlockPlaces;
                    letters = 0;
                }
                Reader r{ld1.data(), ld1.data() + ld1.size()};
                r.longWord(); // the size it takes
                letters += r.word();
                for (; cut != cuts.end() && cut->first < block * 0x8000 + letters; ++cut)
                    out.push_back({cut->second, ""});
            }
            if (scrollFrom == -1 || int64_t(pos) >= scrollFrom)
                out.back().text += recordText(type, ld1.data(), ld1.size(), ld2, references);
        }
    });
    for (Topic &t : out) {
        t.text = tidy(decodeText(t.text));
        const size_t line = std::min(t.text.find('\n'), t.text.size());
        if (!cuts.empty() && text::equalsIgnoreCase(text::trim(t.text.substr(0, line)), t.title))
            t.text = text::trim(t.text.substr(line)); // the heading again
    }
    if (navigation) {
        readContents(contents, linkTarget, *navigation);
        if (navigation->contents.empty())
            for (const Heading &h : headings)
                navigation->contents.push_back({h.depth, h.label, topicAt(h.offset)});
        readKeywords(help, topicAt, *navigation);
        readContexts(help, topicAt, *navigation);
        navigation->contentsTopic = old ? numberedTopic(0) : topicAt(contentsOffset({system, systemSize}));
    }
    return out.empty() ? Error::fail("no topics") : Error::success();
}

std::string plainText(const std::string &text) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == kPictureMark || c == kLinkMark) { // past the number and its closing mark
            const size_t close = text.find(c, i + 1);
            i = close == std::string::npos ? text.size() : close;
        } else if (c != kLinkEnd) {
            out += c;
        }
    }
    return out;
}

std::vector<uint8_t> unpackRuns(const uint8_t *data, size_t size) {
    std::vector<uint8_t> out;
    for (size_t i = 0; i < size;) {
        const uint8_t n = data[i++];
        if (n & 0x80) {
            const size_t count = std::min<size_t>(n & 0x7F, size - i);
            out.insert(out.end(), data + i, data + i + count);
            i += count;
        } else if (i < size) {
            out.insert(out.end(), n, data[i++]);
        }
    }
    return out;
}

namespace {

std::vector<uint8_t> unpackPicture(std::span<const uint8_t> packed, uint8_t packing) {
    switch (packing) {
    case 0:
        return {packed.begin(), packed.end()};
    case 1:
        return unpackRuns(packed.data(), packed.size());
    case 2:
        return decompressLz77(packed.data(), packed.size());
    case 3: {
        const auto once = decompressLz77(packed.data(), packed.size());
        return unpackRuns(once.data(), once.size());
    }
    default:
        return {};
    }
}

bool supportedBitmap(uint32_t width, uint32_t height, uint32_t bits) {
    return width > 0 && height > 0 && width <= 8192 && height <= 8192 &&
           (bits == 1 || bits == 4 || bits == 8 || bits == 24 || bits == 32);
}

Error decodePicturePixels(std::span<const uint8_t> pixels, uint32_t width, uint32_t height, uint32_t bits,
                          size_t rowBytes, const std::vector<uint32_t> &palette, Picture &out) {
    if (pixels.size() < rowBytes * height)
        return Error::fail("its bitmap data is short");
    out.width = int(width);
    out.height = int(height);
    out.rgba.resize(size_t(width) * height * 4);
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t *row = pixels.data() + (height - 1 - y) * rowBytes;
        uint8_t *to = out.rgba.data() + size_t(y) * width * 4;
        for (uint32_t x = 0; x < width; ++x, to += 4) {
            uint32_t bgr = 0;
            if (bits == 24 || bits == 32) {
                const uint8_t *p = row + x * (bits / 8);
                bgr = uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16;
            } else {
                const uint32_t bit = x * bits;
                const uint32_t index = (row[bit / 8] >> (8 - bits - bit % 8)) & ((1u << bits) - 1);
                bgr = index < palette.size() ? palette[index] : 0;
            }
            to[0] = uint8_t(bgr >> 16);
            to[1] = uint8_t(bgr >> 8);
            to[2] = uint8_t(bgr);
            to[3] = 255;
        }
    }
    return Error::success();
}

// Yahtzee's help illustrations wrap a DIB in one full-size META_STRETCHDIB record.
// A metafile's extent in pixels, at Windows' usual 96 to the inch; 0 for
// one that makes no sense.
int metafilePixels(uint32_t mode, int extent) {
    constexpr uint32_t kText = 1;
    constexpr int kMaxPixels = 4096;
    // Units to the inch, by mapping mode: tenths and hundredths of a
    // millimetre, hundredths and thousandths of an inch, twips.
    constexpr int kPerInch[] = {254, 2540, 100, 1000, 1440};
    int pixels = std::abs(extent);
    if (mode != kText) // isotropic and anisotropic ones give hundredths of a millimetre
        pixels = int(int64_t(pixels) * 96 / (mode >= 2 && mode <= 6 ? kPerInch[mode - 2] : 2540));
    return pixels <= kMaxPixels ? pixels : 0;
}

Error readMetafileBitmap(std::span<const uint8_t> bytes, Picture &out) {
    constexpr size_t kHeaderSize = 18;
    if (bytes.size() < kHeaderSize || le16(bytes.data() + 2) != kHeaderSize / 2)
        return Error::fail("invalid Windows metafile header");
    const uint32_t fileWords = le32(bytes.data() + 6);
    if (fileWords < kHeaderSize / 2 || fileWords > bytes.size() / 2)
        return Error::fail("invalid Windows metafile size");
    bytes = bytes.first(size_t(fileWords) * 2);
    constexpr uint16_t kStretchDib = 0x0f43;
    for (size_t at = kHeaderSize; bytes.size() - at >= 6;) {
        const uint8_t *record = bytes.data() + at;
        const uint32_t words = le32(record);
        if (words < 3 || words > (bytes.size() - at) / 2)
            return Error::fail("invalid Windows metafile record size");
        at += size_t(words) * 2;
        if (le16(record + 4) != kStretchDib)
            continue;
        const size_t length = size_t(words) * 2;
        constexpr size_t kDibOffset = 28;
        constexpr size_t kDibHeaderSize = 40;
        if (length < kDibOffset + kDibHeaderSize || le32(record + 6) != 0x00cc0020 || le16(record + 10) != 0 ||
            le32(record + 16) != 0 || le32(record + 24) != 0)
            return Error::fail("unsupported Windows metafile bitmap operation");
        const uint8_t *dib = record + kDibOffset;
        const uint32_t width = le32(dib + 4);
        const uint32_t height = le32(dib + 8);
        const uint16_t bits = le16(dib + 14);
        if (le32(dib) != kDibHeaderSize || le16(dib + 12) != 1 || le32(dib + 16) != 0 ||
            !supportedBitmap(width, height, bits) || le16(record + 12) != height || le16(record + 14) != width ||
            le16(record + 20) != height || le16(record + 22) != width)
            return Error::fail("unsupported Windows metafile bitmap format");
        const uint32_t maximum = bits <= 8 ? 1u << bits : 0;
        const uint32_t used = le32(dib + 32);
        const uint32_t entries = used ? std::min(used, maximum) : maximum;
        const size_t pixelOffset = kDibOffset + kDibHeaderSize + entries * 4;
        if (length < pixelOffset)
            return Error::fail("short Windows metafile bitmap palette");
        std::vector<uint32_t> palette;
        for (uint32_t index = 0; index < entries; ++index)
            palette.push_back(le32(dib + kDibHeaderSize + index * 4));
        return decodePicturePixels({record + pixelOffset, length - pixelOffset}, width, height, bits,
                                   (width * bits + 31) / 32 * 4, palette, out);
    }
    return Error::fail("no full bitmap in the Windows metafile");
}

// A bitmap file, not packed.
Error readBitmapFile(std::span<const uint8_t> file, Picture &out) {
    constexpr size_t kFileHeader = 14;
    constexpr size_t kInfoHeader = 40;
    if (file.size() < kFileHeader + kInfoHeader || file[0] != 'B' || file[1] != 'M')
        return Error::fail("isn't a bitmap");
    const uint8_t *info = file.data() + kFileHeader;
    const uint32_t pixels = le32(&file[10]);
    const uint32_t infoSize = le32(info);
    const uint32_t width = le32(info + 4);
    const uint32_t height = le32(info + 8);
    const uint32_t bits = le16(info + 14);
    if (le32(info + 16) != 0 || !supportedBitmap(width, height, bits) || infoSize < kInfoHeader || pixels > file.size())
        return Error::fail("not a bitmap as read");
    std::vector<uint32_t> palette;
    const uint32_t used = le32(info + 32);
    const size_t colours = bits <= 8 ? (used ? used : 1u << bits) : 0;
    for (size_t i = 0, at = kFileHeader + size_t(infoSize); i < colours && at + 4 <= pixels; ++i, at += 4)
        palette.push_back(le32(&file[at]));
    return decodePicturePixels(file.subspan(pixels), width, height, bits, (width * bits + 31) / 32 * 4, palette, out);
}

} // namespace

Error listPictures(const std::vector<uint8_t> &file, std::vector<int> &out) {
    out.clear();
    HelpFile help{file, {}};
    if (Error err = openHelp(file, help))
        return err;
    for (const auto &[name, extent] : help.files) {
        const size_t bar = name.starts_with('|') ? 1 : 0;
        if (!std::string_view(name).substr(bar).starts_with("bm"))
            continue;
        int number = 0;
        const auto end = name.data() + name.size();
        const auto result = std::from_chars(name.data() + bar + 2, end, number);
        if (result.ec == std::errc{} && result.ptr == end && number >= 0)
            out.push_back(number);
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return Error::success();
}

Error readPicture(const std::vector<uint8_t> &file, int number, Picture &out, const DrawMetafile &draw) {
    out = Picture{};
    HelpFile help{file, {}};
    if (Error err = openHelp(file, help))
        return err;
    const uint8_t *data = nullptr;
    size_t size = 0;
    if (number >= kNamedPictures) {
        if (size_t(number - kNamedPictures) >= help.files.size())
            return Error::fail("no picture " + std::to_string(number));
        const auto &[name, extent] = *std::next(help.files.begin(), number - kNamedPictures);
        const Error err = readBitmapFile(std::span(file).subspan(extent.first, extent.second), out);
        return err ? Error::fail(name + ": " + err.message) : err;
    }
    const std::string name = "|bm" + std::to_string(number);
    // Windows 3.0's name has no bar.
    if ((!help.get(name, data, size) && !help.get(name.substr(1), data, size)) || size < 8)
        return Error::fail("no " + name);
    // The file: magic ("lP" or "lp"), how many pictures, where each starts;
    // the first is read.
    if (le16(data) != 0x506C && le16(data) != 0x706C)
        return Error::fail(name + " isn't a picture file");
    const uint32_t start = le32(data + 4);
    if (start > size - 2)
        return Error::fail(name + " is short");
    const std::span picture{data + start, size - start};
    const uint8_t type = picture[0];
    const uint8_t packing = picture[1];
    if (packing > 3)
        return Error::fail(name + ": a packing that isn't read");
    Reader r{picture.data() + 2, data + size};
    if (type == 8) {
        const uint32_t mode = r.word();
        const uint8_t *extents = r.p;
        r.skip(4);
        const int width = r.bad ? 0 : metafilePixels(mode, int16_t(le16(extents)));
        const int height = r.bad ? 0 : metafilePixels(mode, int16_t(le16(extents + 2)));
        const uint32_t unpackedSize = r.longWord();
        const uint32_t packedSize = r.longWord();
        r.longWord(); // hot spots' size
        const uint32_t packedAt = r.u32();
        r.u32(); // the hot spots'
        if (r.bad || packedAt > picture.size() || packedSize > picture.size() - packedAt)
            return Error::fail(name + ": its metafile is past its end");
        const auto metafile = unpackPicture(picture.subspan(packedAt, packedSize), packing);
        if (metafile.size() != unpackedSize)
            return Error::fail(name + ": its metafile size doesn't match");
        // A whole bitmap comes out at its own size.
        Error err = readMetafileBitmap(metafile, out);
        if (err && draw && width && height) {
            out.width = width;
            out.height = height;
            out.rgba.assign(size_t(width) * size_t(height) * 4, 255);
            err = draw(metafile, out);
        }
        if (err) {
            out = Picture{};
            return Error::fail(name + ": " + err.message);
        }
        return Error::success();
    }
    if (type != 5 && type != 6)
        return Error::fail(name + ": a kind of picture that isn't read");
    r.longWord();
    r.longWord();
    const uint32_t planes = r.word();
    const uint32_t bits = r.word();
    const uint32_t width = r.longWord();
    const uint32_t height = r.longWord();
    const uint32_t colorsUsed = r.longWord();
    r.longWord(); // colours important
    const uint32_t packedSize = r.longWord();
    r.longWord(); // hot spots' size
    const uint32_t packedAt = r.u32();
    r.u32(); // the hot spots'
    if (r.bad || planes != 1 || !supportedBitmap(width, height, bits))
        return Error::fail(name + ": not a picture as read");
    std::vector<uint32_t> palette;
    if (type == 6 && bits <= 8) {
        const uint32_t colors = colorsUsed ? colorsUsed : 1u << bits;
        for (uint32_t i = 0; i < colors && i < 256 && r.has(4); ++i) {
            const uint32_t bgrx = r.u32();
            palette.push_back(bgrx);
        }
    } else if (bits <= 8) { // a device's bitmap: black and white
        for (uint32_t i = 0; i < (1u << bits); ++i)
            palette.push_back(i ? 0xFFFFFF : 0);
    }
    if (packedAt > picture.size() || packedSize > picture.size() - packedAt)
        return Error::fail(name + ": its data is past its end");
    const auto pixels = unpackPicture(picture.subspan(packedAt, packedSize), packing);
    // Bitmaps use whole 4-byte rows for a DIB or 2-byte rows for a device bitmap.
    const size_t rowBytes = type == 6 ? (width * bits + 31) / 32 * 4 : (width * bits + 15) / 16 * 2;
    if (Error err = decodePicturePixels(pixels, width, height, bits, rowBytes, palette, out))
        return Error::fail(name + ": " + err.message);
    return Error::success();
}

} // namespace reluva::winhelp
