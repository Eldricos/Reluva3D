// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Read from Inno Setup's own sources (the Inno Setup License), tags
// is-5_5_5 to is-7_1_1, as their documentation: Struct.pas (later
// Shared.Struct.pas: the records and their sizes in each version),
// SetupLdr.dpr and Main.pas (how Setup finds and reads its data),
// CompressedBlockReader, FileClass and Compress units (the blocks and
// chunks), Setup.MainFunc.pas and Setup.WizardForm.pas (which entries
// Setup processes, and the components and tasks chosen at first);
// innoextract (zlib licence) for the layouts it reads. The layouts in
// each version are in docs/common/inno.md.

#include "common/inno.h"

#include "common/archive.h"
#include "common/bzip2.h"
#include "common/inflate.h"
#include "common/lzma_raw.h"
#include "common/sha1.h"
#include "common/sha256.h"
#include "common/text.h"
#include "common/zip.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <map>
#include <optional>
#include <set>
#include <string_view>

namespace reluva {

namespace {

// SetupLdrOffsetTableID. Version 1 of the table (to 6.4) holds 32-bit
// offsets, version 2 (6.5 on) 64-bit ones; each ends with a CRC-32.
constexpr std::array<uint8_t, 12> kTableId{'r', 'D', 'l', 'P', 't', 'S', 0xcd, 0xe6, 0xd7, 0x7b, 0x0b, 0x2a};
constexpr size_t kTable1 = 44;
constexpr size_t kTable2 = 64;
constexpr size_t kIdSize = 64;
constexpr size_t kEncryptionHeader = 49; // 6.5 on, after its own CRC-32
constexpr std::string_view kIdStart = "Inno Setup Setup Data (";
constexpr std::array<uint8_t, 4> kChunkId{'z', 'l', 'b', 0x1a};
constexpr size_t kMaxBlock = 256 * 1024 * 1024; // far more than the entries, messages and images come to
constexpr size_t kCallBuffer = 64 * 1024;       // Setup undoes the call transform on what it reads at a time
// Windows 10 22H2 as Setup packs a version: major, minor, build.
constexpr uint32_t kWindows10 = 10u << 24 | 0u << 16 | 19045u;

uint16_t le16(const uint8_t *p) {
    return static_cast<uint16_t>(p[0] | p[1] << 8);
}

uint32_t le32(const uint8_t *p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

uint64_t le64(const uint8_t *p) {
    return uint64_t(le32(p)) | uint64_t(le32(p + 4)) << 32;
}

bool readAt(std::ifstream &in, uint64_t at, uint8_t *out, size_t size) {
    in.clear();
    in.seekg(static_cast<std::streamoff>(at));
    in.read(reinterpret_cast<char *>(out), static_cast<std::streamsize>(size));
    return static_cast<size_t>(in.gcount()) == size;
}

std::string utf8(const std::filesystem::path &path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

bool sameText(std::string_view a, std::string_view b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
           });
}

// Each SetupID with its own record layouts; an ID stays the same over the
// releases that kept the records (6.1.0 is 6.1.0 to 6.2.2, say).
enum Version : uint8_t {
    k5500,
    k5506,
    k5507,
    k6000,
    k6100,
    k6300,
    k6401,
    k6402,
    k6403,
    k6500,
    k6502,
    k6600,
    k6601,
    k6700,
    k7001,
    k7003,
    k7101,
    kVersions,
};

constexpr std::array<std::string_view, kVersions> kVersionNames{
    "5.5.0", "5.5.6", "5.5.7", "6.0.0", "6.1.0", "6.3.0",   "6.4.0.1", "6.4.2", "6.4.3",
    "6.5.0", "6.5.2", "6.6.0", "6.6.1", "6.7.0", "7.0.0.1", "7.0.0.3", "7.1.1",
};

// The header's strings, its fixed part, and where CompressMethod and
// Options are in that, in the Unicode builds.
struct HeaderLayout {
    uint8_t strings;
    uint16_t fixed;
    uint16_t compress;
    uint16_t options;
};

constexpr std::array<HeaderLayout, kVersions> kHeaders{{
    {27, 160, 141, 154},
    {28, 160, 141, 154},
    {28, 157, 138, 151},
    {30, 167, 148, 161},
    {30, 167, 148, 161},
    {32, 166, 148, 159},
    {32, 177, 160, 171},
    {33, 177, 160, 171},
    {33, 177, 160, 171},
    {34, 133, 116, 127},
    {34, 141, 124, 135},
    {34, 149, 132, 143},
    {34, 150, 133, 144},
    {39, 162, 143, 154},
    {39, 162, 143, 154},
    {39, 166, 147, 158},
    {38, 166, 147, 158},
}};

// A record: its Strings (UTF-16 or the code page), then its AnsiStrings,
// each a 32-bit byte count and the bytes, then a fixed part of raw fields.
struct Shape {
    uint8_t strings = 0;
    uint8_t ansiStrings = 0;
    uint16_t fixed = 0;
};

struct Layout {
    Version version = k5500;
    bool unicode = true;
    bool encryptionHeader = false; // 6.5 on
    bool wideBlocks = false;       // 6.7 on: a block's stored size is 64-bit
    Shape header;
    Shape language;
    Shape type;
    Shape component;
    Shape task;
    Shape dir;
    Shape issig;
    Shape file;
    Shape icon;
    Shape ini;
    Shape registry;
    Shape deletion;
    Shape run;
    size_t counts = 16; // 17 from 6.5, with the ISSig keys'
    size_t countsAt = 0;
    size_t compressAt = 0;
    size_t optionsAt = 0;
    unsigned passwordBit = 10;
    int encryptedBit = -1; // the header's flag, to 6.4
    size_t componentVersion = 13;
    size_t taskVersion = 5;
    size_t taskOptions = 25;
    size_t fileVersion = 0;
    size_t fileLocation = 20;
    size_t fileOptions = 38;
    size_t fileType = 42;
    unsigned gacBit = 31;
    int downloadBit = -1;
    int extractBit = -1;
    size_t location = 74; // a file location entry's size
    bool wideStart = false;
    size_t locationSizes = 12; // its offset in the chunk, its size and the chunk's, 64-bit each
    size_t locationHash = 36;
    size_t hashSize = 20;
    size_t locationFlags = 72;
    unsigned callBit = 4;
    unsigned chunkEncryptedBit = 6;
    unsigned compressedBit = 7;
};

Layout layoutOf(Version v, bool unicode) {
    Layout l;
    l.version = v;
    l.unicode = unicode;
    // ANSI builds (to 5.5.7) start their header with 32 bytes of lead bytes.
    const size_t lead = unicode ? 0 : 32;
    const HeaderLayout &h = kHeaders[v];
    l.header = {h.strings, 4, static_cast<uint16_t>(h.fixed + lead)};
    l.countsAt = lead;
    l.compressAt = h.compress + lead;
    l.optionsAt = h.options + lead;
    l.encryptionHeader = v >= k6500;
    l.wideBlocks = v >= k6700;
    l.counts = v >= k6500 ? 17 : 16;
    l.passwordBit = v >= k6401 ? 6 : 10;
    l.encryptedBit = v >= k6500 ? -1 : v >= k6401 ? 31 : v >= k6000 ? 36 : 37;
    l.language = v >= k6600 ? Shape{4, 4, 19} : Shape{6, 4, static_cast<uint16_t>(unicode ? 21 : 25)};
    l.type = {4, 0, 30};
    // 6.7 makes the components' and tasks' Level a byte.
    const bool byteLevels = v >= k6700;
    l.component = {5, 0, static_cast<uint16_t>(byteLevels ? 39 : 42)};
    l.componentVersion = byteLevels ? 10 : 13;
    l.task = {6, 0, static_cast<uint16_t>(byteLevels ? 23 : 26)};
    l.taskVersion = byteLevels ? 2 : 5;
    l.taskOptions = byteLevels ? 22 : 25;
    l.dir = {7, 0, 27};
    l.issig = {3, 0, 0};
    // 6.5 puts the file's verification (a SHA-256 and its kind) first in its fixed part.
    if (v >= k6500) {
        const uint16_t fixed = v >= k7003 ? 81 : v >= k6700 ? 80 : 77;
        l.file = {15, 1, fixed};
        l.fileVersion = 33;
        l.fileLocation = 53;
        l.fileOptions = v >= k7003 ? 72 : 71;
        l.fileType = fixed - 1u;
        // 7.0.0.3 drops the two flags for 32 and 64 bits before these.
        l.gacBit = v >= k7003 ? 29 : 31;
        l.downloadBit = v >= k7003 ? 30 : 32;
        l.extractBit = v >= k7003 ? 31 : 33;
    } else {
        l.file = {10, 0, 43};
    }
    l.icon = {13, 0, static_cast<uint16_t>(v >= k6100 ? 48 : 32)};
    l.ini = {10, 0, 21};
    l.registry = {9, 0, static_cast<uint16_t>(v >= k7003 ? 30 : 29)};
    l.deletion = {7, 0, 21};
    l.run = {static_cast<uint8_t>(v >= k7001 ? 14 : 13), 0, static_cast<uint16_t>(v >= k7003 ? 28 : 27)};
    // File locations: SHA-256 from 6.4, a one-byte set of flags from
    // 6.4.3, a 64-bit chunk start from 6.5.2.
    l.wideStart = v >= k6502;
    l.locationSizes = l.wideStart ? 16 : 12;
    l.locationHash = l.wideStart ? 40 : 36;
    l.hashSize = v >= k6401 ? 32 : 20;
    l.locationFlags = l.wideStart ? 88 : v >= k6401 ? 84 : 72;
    if (v >= k6403) {
        l.callBit = 2;
        l.chunkEncryptedBit = 3;
        l.compressedBit = 4;
    }
    l.location = v >= k6502 ? 89 : v >= k6403 ? 85 : v >= k6401 ? 87 : v >= k6300 ? 75 : 74;
    return l;
}

bool bit(const uint8_t *set, unsigned n) {
    return (set[n / 8] >> (n % 8)) & 1;
}

// One record as read: its Strings in UTF-8, its AnsiStrings as stored, and
// its fixed part.
struct Record {
    std::vector<std::string> strings;
    std::vector<std::string> ansi;
    std::vector<uint8_t> fixed;
};

class Records {
public:
    Records(const std::vector<uint8_t> &data, bool unicode) : _data(data), _unicode(unicode) {}

    bool read(const Shape &shape, Record &out) {
        out.strings.resize(shape.strings);
        out.ansi.resize(shape.ansiStrings);
        for (auto &s : out.strings) {
            std::string_view raw;
            if (!bytes(raw))
                return false;
            if (_unicode) {
                std::vector<uint16_t> units(raw.size() / 2);
                for (size_t i = 0; i < units.size(); ++i)
                    units[i] = le16(reinterpret_cast<const uint8_t *>(raw.data()) + i * 2);
                s = text::utf16leToUtf8(units.data(), units.size());
            } else {
                s = text::windows1252ToUtf8(raw);
            }
        }
        for (auto &s : out.ansi) {
            std::string_view raw;
            if (!bytes(raw))
                return false;
            s = raw;
        }
        if (shape.fixed > _data.size() - _at)
            return false;
        out.fixed.assign(_data.begin() + static_cast<ptrdiff_t>(_at),
                         _data.begin() + static_cast<ptrdiff_t>(_at + shape.fixed));
        _at += shape.fixed;
        return true;
    }

    // Each record takes 4 bytes at least, so a count past this is damage.
    size_t most() const { return (_data.size() - _at) / 4; }

private:
    bool bytes(std::string_view &out) {
        if (_data.size() - _at < 4)
            return false;
        const uint32_t size = le32(&_data[_at]);
        _at += 4;
        if (size > _data.size() - _at)
            return false;
        out = {reinterpret_cast<const char *>(&_data[_at]), size};
        _at += size;
        return true;
    }

    const std::vector<uint8_t> &_data;
    bool _unicode;
    size_t _at = 0;
};

// Setup's own test (InstallOnThisVersion) of an entry's MinVersion and
// OnlyBelowVersion, as on Windows 10 with no service pack: each a 9x
// version (unused here), an NT version and its service pack.
bool runsOnWindows10(const uint8_t *versions) {
    const uint32_t minimum = le32(versions + 4);
    const uint32_t below = le32(versions + 14);
    const uint16_t belowPack = le16(versions + 18);
    if (minimum == 0 || kWindows10 < minimum)
        return false;
    if ((kWindows10 >> 16) == (minimum >> 16) && le16(versions + 8) > 0)
        return false;
    if (below == 0)
        return true;
    // A build of 0 matches any build.
    const uint32_t ours = (below & 0xffff) == 0 ? kWindows10 & 0xffff0000 : kWindows10;
    return !(ours > below || (ours == below && belowPack == 0));
}

// Setup's expressions for Components, Tasks and Languages: "or" over "and"
// over "not", brackets and names; a name where an "or" could be counts as
// one, so a list of names is any of them.
class Expression {
public:
    Expression(std::string_view text, const std::function<bool(std::string_view)> &has) : _text(text), _has(has) {
        next();
    }

    // False when it can't be read.
    bool eval(bool &value) {
        value = expression();
        return _ok && _kind == Kind::kEnd;
    }

private:
    enum class Kind { kEnd, kOpen, kClose, kNot, kAnd, kOr, kTrue, kFalse, kName };

    void next() {
        while (_at < _text.size() && static_cast<unsigned char>(_text[_at]) <= ' ')
            ++_at;
        if (_at == _text.size()) {
            _kind = Kind::kEnd;
            return;
        }
        const char c = _text[_at];
        if (c == '(' || c == ')') {
            _kind = c == '(' ? Kind::kOpen : Kind::kClose;
            ++_at;
            return;
        }
        const auto inName = [](char x) { return std::isalnum(static_cast<unsigned char>(x)) || x == '_' || x == '\\'; };
        if (!inName(c)) {
            _ok = false;
            _kind = Kind::kEnd;
            return;
        }
        const size_t from = _at;
        while (_at < _text.size() && inName(_text[_at]))
            ++_at;
        _name = _text.substr(from, _at - from);
        _kind = sameText(_name, "not")     ? Kind::kNot
                : sameText(_name, "and")   ? Kind::kAnd
                : sameText(_name, "or")    ? Kind::kOr
                : sameText(_name, "true")  ? Kind::kTrue
                : sameText(_name, "false") ? Kind::kFalse
                                           : Kind::kName;
    }

    bool expression() {
        bool value = term();
        while (_ok && (_kind == Kind::kOr || _kind == Kind::kName)) {
            if (_kind == Kind::kOr)
                next();
            value = term() || value;
        }
        return value;
    }

    bool term() {
        bool value = factor();
        while (_ok && _kind == Kind::kAnd) {
            next();
            value = factor() && value;
        }
        return value;
    }

    bool factor() {
        switch (_kind) {
        case Kind::kOpen: {
            next();
            const bool value = expression();
            if (_kind != Kind::kClose)
                _ok = false;
            next();
            return value;
        }
        case Kind::kNot:
            next();
            return !factor();
        case Kind::kTrue:
        case Kind::kFalse:
        case Kind::kName: {
            const bool value = _kind == Kind::kTrue || (_kind == Kind::kName && _has(_name));
            next();
            return value;
        }
        default:
            _ok = false;
            return false;
        }
    }

    std::string_view _text;
    const std::function<bool(std::string_view)> &_has;
    size_t _at = 0;
    Kind _kind = Kind::kEnd;
    std::string_view _name;
    bool _ok = true;
};

// Where a file goes, from its destination as Setup has it ("{app}\data\x").
enum class Place { kApp, kTemp, kOutside, kComputed };

Place destination(std::string_view dest, std::string &name) {
    name.clear();
    const auto startsWith = [&](std::string_view constant) {
        return dest.size() >= constant.size() && sameText(dest.substr(0, constant.size()), constant);
    };
    if (startsWith("{tmp}"))
        return Place::kTemp;
    if (!startsWith("{app}")) {
        if (!dest.starts_with("{") || dest.starts_with("{{"))
            return Place::kOutside;
        // A constant with a parameter ({code:...}, {reg:...}) is worked
        // out as Setup runs; a plain one is a folder of Windows'.
        const size_t close = dest.find('}');
        return close != std::string_view::npos && dest.substr(0, close).find(':') == std::string_view::npos
                   ? Place::kOutside
                   : Place::kComputed;
    }
    std::string path;
    const std::string_view rest = dest.substr(5);
    for (size_t i = 0; i < rest.size(); ++i) {
        if (rest[i] == '{') {
            if (i + 1 < rest.size() && rest[i + 1] == '{') {
                path += '{';
                ++i;
                continue;
            }
            return Place::kComputed;
        }
        path += rest[i] == '\\' ? '/' : rest[i];
    }
    for (size_t from = 0; from <= path.size();) {
        size_t to = path.find('/', from);
        if (to == std::string::npos)
            to = path.size();
        const std::string_view part(path.data() + from, to - from);
        from = to + 1;
        if (part.empty() || part == ".")
            continue;
        if (part == "..")
            return Place::kOutside;
        name += (name.empty() ? "" : "/") + std::string(part);
    }
    return name.empty() ? Place::kComputed : Place::kApp;
}

// Undoes Setup's call transform on one buffer as it reads it: the
// relative target after an E8 or E9 had been made absolute, from the
// file's start, for a better ratio.
void restoreCalls(uint8_t *buf, size_t size, uint32_t offset) {
    if (size < 5)
        return;
    for (size_t i = 0; i < size - 4;) {
        if (buf[i] != 0xe8 && buf[i] != 0xe9) {
            ++i;
            continue;
        }
        ++i;
        // A high byte other than 00 or FF is likely not a target; it's left alone.
        if (buf[i + 3] == 0x00 || buf[i + 3] == 0xff) {
            const uint32_t addr = (offset + static_cast<uint32_t>(i) + 4) & 0xffffff;
            const uint32_t rel = (uint32_t(buf[i]) | uint32_t(buf[i + 1]) << 8 | uint32_t(buf[i + 2]) << 16) - addr;
            // The high byte was flipped where bit 23 was set, so it's 00 either way.
            if (rel & 0x800000)
                buf[i + 3] = static_cast<uint8_t>(~buf[i + 3]);
            buf[i] = static_cast<uint8_t>(rel);
            buf[i + 1] = static_cast<uint8_t>(rel >> 8);
            buf[i + 2] = static_cast<uint8_t>(rel >> 16);
        }
        i += 4;
    }
}

bool hashMatches(const uint8_t *data, size_t size, const std::vector<uint8_t> &hash) {
    if (hash.size() == 20) {
        Sha1 sha;
        sha.update(data, size);
        const auto digest = sha.digest();
        return std::equal(digest.begin(), digest.end(), hash.begin());
    }
    Sha256 sha;
    sha.update(data, size);
    static constexpr std::string_view kHex = "0123456789abcdef";
    std::string hex;
    for (const uint8_t b : hash) {
        hex += kHex[b >> 4];
        hex += kHex[b & 15];
    }
    return sha.hexDigest() == hex;
}

std::string listed(const std::vector<std::string> &names) {
    std::string out;
    const size_t shown = std::min<size_t>(names.size(), 3);
    for (size_t i = 0; i < shown; ++i)
        out += (i ? ", " : "") + names[i];
    if (names.size() > shown)
        out += " and " + std::to_string(names.size() - shown) + " more";
    return out;
}

// What Reluva can't do for the installer, each reason with what it names.
class Refusals {
public:
    void add(const std::string &reason, const std::string &what = "") {
        const auto [it, added] = _refused.try_emplace(reason);
        if (added)
            _reasons.push_back(reason);
        auto &list = it->second;
        if (!what.empty() && std::find(list.begin(), list.end(), what) == list.end())
            list.push_back(what);
    }

    bool empty() const { return _reasons.empty(); }

    std::string why() const {
        std::string out;
        for (size_t i = 0; i < _reasons.size(); ++i) {
            const auto &names = _refused.at(_reasons[i]);
            out += (i == 0                     ? ""
                    : i + 1 == _reasons.size() ? " and "
                                               : ", ") +
                   _reasons[i] + (names.empty() ? "" : " (" + listed(names) + ")");
        }
        return out;
    }

private:
    std::map<std::string, std::vector<std::string>> _refused;
    std::vector<std::string> _reasons;
};

// A compressed block of the setup data: a CRC-32 of its header, its stored
// size (64-bit from 6.7) and whether it's compressed; then its bytes in
// pieces of up to 4,096, each after its own CRC-32. Compressed, they're
// LZMA with its 5 bytes of properties and no end marker.
bool readBlock(std::ifstream &in, uint64_t &at, uint64_t end, bool wide, std::vector<uint8_t> &out) {
    const size_t headerSize = wide ? 13 : 9;
    std::array<uint8_t, 13> header{};
    if (at > end || end - at < headerSize || !readAt(in, at, header.data(), headerSize) ||
        crc32(header.data() + 4, headerSize - 4) != le32(header.data()))
        return false;
    const uint64_t stored = wide ? le64(&header[4]) : le32(&header[4]);
    const bool compressed = header[headerSize - 1] != 0;
    at += headerSize;
    if (stored > end - at || stored > kMaxBlock + kMaxBlock / 1024)
        return false;
    std::vector<uint8_t> raw(static_cast<size_t>(stored));
    if (!readAt(in, at, raw.data(), raw.size()))
        return false;
    at += stored;
    std::vector<uint8_t> joined;
    joined.reserve(raw.size());
    for (size_t i = 0; i < raw.size();) {
        if (raw.size() - i < 5)
            return false;
        const size_t piece = std::min<size_t>(4096, raw.size() - i - 4);
        if (crc32(&raw[i + 4], piece) != le32(&raw[i]))
            return false;
        joined.insert(joined.end(), raw.begin() + static_cast<ptrdiff_t>(i + 4),
                      raw.begin() + static_cast<ptrdiff_t>(i + 4 + piece));
        i += 4 + piece;
    }
    if (!compressed) {
        out = std::move(joined);
        return true;
    }
    return !decodeLzma(LzmaKind::kLzma1, joined.data(), joined.size(), kMaxBlock, LzmaEnd::kLimit, out);
}

} // namespace

bool isInnoTable(const uint8_t *head, size_t size) {
    if (size < kTable1 || !std::equal(kTableId.begin(), kTableId.end(), head))
        return false;
    const uint32_t version = le32(head + 12);
    if (version == 1)
        return crc32(head, kTable1 - 4) == le32(head + kTable1 - 4);
    return version == 2 && size >= kTable2 && crc32(head, kTable2 - 4) == le32(head + kTable2 - 4);
}

Error InnoInstaller::chunk(std::ifstream &in, const Location &at, uint64_t need, std::vector<uint8_t> &out) const {
    const std::string damaged = _where + " is a damaged Inno Setup installer";
    if (need > _maxFileBytes)
        return Error::fail(_where + " is too large to unpack");
    const uint64_t from = _chunksAt + at.start;
    std::array<uint8_t, 4> id{};
    if (from > _fileSize || _fileSize - from < 4 + at.packed || !readAt(in, from, id.data(), id.size()) ||
        id != kChunkId)
        return Error::fail(damaged);
    std::vector<uint8_t> packed(static_cast<size_t>(at.packed));
    if (!readAt(in, from + 4, packed.data(), packed.size()))
        return Error::fail("Can't read " + _where);
    out.clear();
    Error e = Error::success();
    const auto maxSize = static_cast<size_t>(_maxFileBytes);
    if (!at.compressed) {
        out = std::move(packed);
    } else {
        switch (_method) {
        case Method::kStored:
            return Error::fail(damaged);
        case Method::kZlib: {
            // zlib's two bytes first: deflate, a window it allows, a check that adds up, no dictionary.
            if (packed.size() < 2 || (packed[0] & 0x0f) != 8 || (packed[0] >> 4) > 7 ||
                (packed[0] << 8 | packed[1]) % 31 || (packed[1] & 0x20))
                return Error::fail(damaged);
            size_t used = 0;
            e = inflateStream(packed.data() + 2, packed.size() - 2, out, used, maxSize);
            break;
        }
        case Method::kBzip2:
            e = decodeBzip2(packed.data(), packed.size(), out, maxSize);
            break;
        case Method::kLzma1:
        case Method::kLzma2:
            e = decodeLzma(_method == Method::kLzma1 ? LzmaKind::kLzma1 : LzmaKind::kLzma2, packed.data(),
                           packed.size(), static_cast<size_t>(need), LzmaEnd::kLimit, out);
            break;
        }
    }
    if (e)
        return Error::fail("Can't unpack a file from " + _where + ": " + e.message);
    if (out.size() < need)
        return Error::fail(damaged);
    return Error::success();
}

Error InnoInstaller::unpack(std::ifstream &in, const std::function<Error(size_t, std::vector<uint8_t> &)> &each) const {
    std::vector<uint8_t> unpacked;
    std::optional<uint64_t> unpackedStart;
    for (size_t i = 0; i < _files.size(); ++i) {
        const Location &at = _locations[i];
        if (unpackedStart != at.start) {
            // Files are in chunk order, so each chunk is unpacked once.
            uint64_t need = 0;
            for (size_t j = i; j < _files.size() && _locations[j].start == at.start; ++j)
                need = std::max(need, _locations[j].offset + _locations[j].size);
            if (Error e = chunk(in, at, need, unpacked))
                return e;
            unpackedStart = at.start;
        }
        std::vector<uint8_t> bytes(unpacked.begin() + static_cast<ptrdiff_t>(at.offset),
                                   unpacked.begin() + static_cast<ptrdiff_t>(at.offset + at.size));
        if (at.calls)
            for (size_t from = 0; from < bytes.size(); from += kCallBuffer)
                restoreCalls(&bytes[from], std::min(kCallBuffer, bytes.size() - from), static_cast<uint32_t>(from));
        if (!hashMatches(bytes.data(), bytes.size(), at.hash))
            return Error::fail(_where + ": " + _files[i].name + " doesn't match its hash");
        if (Error e = each(i, bytes))
            return e;
    }
    return Error::success();
}

Error InnoInstaller::open(const std::filesystem::path &path, uint64_t offset, size_t maxFiles, uint64_t maxFileBytes,
                          uint64_t maxTotalBytes) {
    _path = path;
    _where = utf8(path.filename());
    _maxFileBytes = maxFileBytes;
    _files.clear();
    _locations.clear();
    const std::string damaged = _where + " is a damaged Inno Setup installer";
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in)
        return Error::fail("Can't read " + _where);
    _fileSize = static_cast<uint64_t>(in.tellg());
    std::array<uint8_t, kTable2> table{};
    const size_t tableSize = static_cast<size_t>(std::min<uint64_t>(kTable2, _fileSize - std::min(offset, _fileSize)));
    if (!readAt(in, offset, table.data(), tableSize) || !isInnoTable(table.data(), tableSize))
        return Error::fail(_where + " isn't an Inno Setup installer");
    const bool table2 = le32(&table[12]) == 2;
    const uint64_t dataAt = table2 ? le64(&table[40]) : le32(&table[32]);
    _chunksAt = table2 ? le64(&table[48]) : le32(&table[36]);

    std::array<uint8_t, kIdSize> idBytes{};
    if (dataAt > _fileSize || _fileSize - dataAt < kIdSize || !readAt(in, dataAt, idBytes.data(), idBytes.size()))
        return Error::fail(damaged);
    const std::string_view id(reinterpret_cast<const char *>(idBytes.data()),
                              std::find(idBytes.begin(), idBytes.end(), 0) - idBytes.begin());
    const std::string unknown =
        _where + " is an Inno Setup installer of a version Reluva doesn't read (" + text::windows1252ToUtf8(id) + ")";
    // The ID is padded with NULs, which Setup compares too.
    if (std::any_of(idBytes.begin() + static_cast<ptrdiff_t>(id.size()), idBytes.end(), [](uint8_t c) { return c; }))
        return Error::fail(damaged);
    if (!id.starts_with(kIdStart) || id.find(')') == std::string_view::npos)
        return Error::fail(unknown);
    const std::string_view name = id.substr(kIdStart.size(), id.find(')') - kIdStart.size());
    const std::string_view suffix = id.substr(id.find(')') + 1);
    const auto known = std::find(kVersionNames.begin(), kVersionNames.end(), name);
    if (known == kVersionNames.end() || (!suffix.empty() && suffix != " (u)"))
        return Error::fail(unknown);
    const auto version = static_cast<Version>(known - kVersionNames.begin());
    // Unicode builds of 5.5 to 6.2 say so; 6.0 on are only Unicode, and
    // 6.3 on stop saying so.
    const bool unicode = !suffix.empty() || version >= k6300;
    if (!unicode && version >= k6000)
        return Error::fail(unknown);
    const Layout layout = layoutOf(version, unicode);

    Refusals refusals;
    uint64_t at = dataAt + kIdSize;
    if (layout.encryptionHeader) {
        std::array<uint8_t, 4 + kEncryptionHeader> header{};
        if (_fileSize - at < header.size() || !readAt(in, at, header.data(), header.size()) ||
            crc32(&header[4], kEncryptionHeader) != le32(header.data()))
            return Error::fail(damaged);
        at += header.size();
        // 1 encrypts the files' chunks; 2 the entries too, so there's nothing more to read.
        if (header[4] != 0)
            refusals.add("keeps its files encrypted");
        if (header[4] > 1)
            return Error::fail(_where + " is an installer that " + refusals.why() + ", which Reluva can't do for it");
    }
    std::vector<uint8_t> entries;
    std::vector<uint8_t> locations;
    if (!readBlock(in, at, _fileSize, layout.wideBlocks, entries) ||
        !readBlock(in, at, _fileSize, layout.wideBlocks, locations))
        return Error::fail(damaged);

    Records records(entries, unicode);
    Record header;
    if (!records.read(layout.header, header))
        return Error::fail(damaged);
    std::vector<size_t> counts(layout.counts);
    for (size_t i = 0; i < counts.size(); ++i) {
        const auto count = static_cast<int32_t>(le32(&header.fixed[layout.countsAt + i * 4]));
        if (count < 0)
            return Error::fail(damaged);
        counts[i] = static_cast<size_t>(count);
    }
    // In the header's order: languages, messages, permissions, types,
    // components, tasks, folders, [ISSig keys], files, file locations,
    // icons, INI, registry, install deletes, uninstall deletes, runs,
    // uninstall runs.
    const size_t keys = layout.counts == 17 ? 1 : 0;
    const auto countOf = [&](size_t i) { return counts[i < 7 ? i : i + keys]; };
    const uint8_t method = header.fixed[layout.compressAt];
    if (method > 4)
        return Error::fail(damaged);
    _method = static_cast<Method>(method);
    const uint8_t *options = &header.fixed[layout.optionsAt];
    if (bit(options, layout.passwordBit))
        refusals.add("asks for a password");
    if (layout.encryptedBit >= 0 && bit(options, static_cast<unsigned>(layout.encryptedBit)))
        refusals.add("keeps its files encrypted");
    if (!header.ansi[3].empty()) // CompiledCodeText: its [Code], compiled
        refusals.add("runs code of its own as it installs");
    if (_chunksAt == 0)
        refusals.add("keeps its files in other files beside it");

    const auto readAll = [&](size_t count, const Shape &shape, std::vector<Record> &out) {
        if (count > records.most())
            return false;
        out.resize(count);
        for (auto &record : out)
            if (!records.read(shape, record))
                return false;
        return true;
    };
    std::vector<Record> languages;
    std::vector<Record> types;
    std::vector<Record> components;
    std::vector<Record> tasks;
    std::vector<Record> files;
    std::vector<Record> registry;
    std::vector<Record> ini;
    std::vector<Record> deletions;
    std::vector<Record> runs;
    std::vector<Record> skipped;
    if (!readAll(countOf(0), layout.language, languages) || !readAll(countOf(1), {2, 0, 4}, skipped) ||
        !readAll(countOf(2), {0, 1, 0}, skipped) || !readAll(countOf(3), layout.type, types) ||
        !readAll(countOf(4), layout.component, components) || !readAll(countOf(5), layout.task, tasks) ||
        !readAll(countOf(6), layout.dir, skipped) || (keys && !readAll(counts[7], layout.issig, skipped)) ||
        !readAll(countOf(7), layout.file, files) || !readAll(countOf(9), layout.icon, skipped) ||
        !readAll(countOf(10), layout.ini, ini) || !readAll(countOf(11), layout.registry, registry) ||
        !readAll(countOf(12), layout.deletion, deletions) || !readAll(countOf(13), layout.deletion, skipped) ||
        !readAll(countOf(14), layout.run, runs))
        return Error::fail(damaged);
    const size_t locationCount = countOf(8);
    if (locations.size() != locationCount * layout.location)
        return Error::fail(damaged);

    // The choices as Setup starts: the components of its first type, the
    // tasks checked at first, and any of its languages.
    std::set<std::string> chosenComponents;
    std::set<std::string> chosenTasks;
    bool readable = true;
    const auto holds = [](const std::set<std::string> &names) {
        return [&names](std::string_view name) { return names.contains(text::toLower(std::string(name))); };
    };
    const auto test = [&](std::string_view expression, const std::function<bool(std::string_view)> &has) {
        bool value = true;
        if (!expression.empty() && !Expression(expression, has).eval(value))
            readable = false;
        return value;
    };
    const auto anyLanguage = [&](std::string_view expression) {
        if (expression.empty())
            return true;
        return std::any_of(languages.begin(), languages.end(), [&](const Record &language) {
            return test(expression, [&](std::string_view name) { return sameText(name, language.strings[0]); });
        });
    };
    // Components, tasks and languages; a Check needs [Code], refused already.
    const auto processed = [&](const std::string &components, const std::string &tasks, const std::string &langs,
                               const uint8_t *versions) {
        return runsOnWindows10(versions) && test(components, holds(chosenComponents)) &&
               test(tasks, holds(chosenTasks)) && anyLanguage(langs);
    };
    if (!types.empty()) {
        const std::string first = text::toLower(types[0].strings[0]);
        for (const Record &component : components) {
            bool inType = false;
            for (const std::string &type : text::split(component.strings[2], ','))
                inType = inType || text::toLower(type) == first;
            if (inType && runsOnWindows10(&component.fixed[layout.componentVersion]) &&
                anyLanguage(component.strings[3]))
                chosenComponents.insert(text::toLower(component.strings[0]));
        }
    }
    // A task Setup doesn't show takes its children with it (CreateTaskButtons).
    size_t nextLevel = 0;
    for (const Record &task : tasks) {
        const size_t level = layout.version >= k6700 ? task.fixed[0] : le32(task.fixed.data());
        const bool shown =
            level <= nextLevel && processed(task.strings[3], "", task.strings[4], &task.fixed[layout.taskVersion]);
        nextLevel = shown ? level + 1 : std::min(nextLevel, level);
        const bool unchecked = task.fixed[layout.taskOptions] & 2;
        if (shown && !unchecked)
            chosenTasks.insert(text::toLower(task.strings[0]));
    }

    // Registry, INI and runs share their conditions' places: the last
    // five Strings but one (Components, Tasks, Languages, Check, then
    // AfterInstall and BeforeInstall).
    const auto refuseEach = [&](const std::vector<Record> &list, size_t components, const std::string &reason,
                                size_t shown) {
        for (const Record &r : list)
            if (processed(r.strings[components], r.strings[components + 1], r.strings[components + 2], r.fixed.data()))
                refusals.add(reason, r.strings[shown]);
    };
    refuseEach(registry, 3, "writes to the registry", 0);
    refuseEach(ini, 4, "writes settings into files", 0);
    refuseEach(deletions, 1, "deletes files", 0);
    refuseEach(runs, 7, "runs programs as it installs", 0);

    struct Chosen {
        std::string name;
        size_t location;
    };
    std::map<std::string, Chosen> byName;
    std::vector<std::string> order;
    for (const Record &file : files) {
        const uint8_t *fixed = file.fixed.data();
        const uint8_t *fileOptions = fixed + layout.fileOptions;
        // The uninstaller, which Setup writes itself; and files only for [Code].
        if (fixed[layout.fileType] != 0 || bit(fileOptions, 19))
            continue;
        if (!processed(file.strings[4], file.strings[5], file.strings[6], fixed + layout.fileVersion))
            continue;
        const std::string &dest = file.strings[1];
        if (bit(fileOptions, 4) || bit(fileOptions, 5) || bit(fileOptions, layout.gacBit))
            refusals.add("registers files with Windows", dest);
        if (layout.downloadBit >= 0 && bit(fileOptions, static_cast<unsigned>(layout.downloadBit))) {
            refusals.add("downloads files", dest);
            continue;
        }
        if (layout.extractBit >= 0 && bit(fileOptions, static_cast<unsigned>(layout.extractBit))) {
            refusals.add("unpacks archives as it installs", dest);
            continue;
        }
        const auto location = static_cast<int32_t>(le32(fixed + layout.fileLocation));
        if (location < 0) {
            refusals.add("copies files from outside the installer", file.strings[0]);
            continue;
        }
        if (static_cast<size_t>(location) >= locationCount)
            return Error::fail(damaged);
        // Installed, then deleted once it's done.
        if (bit(fileOptions, 3))
            continue;
        std::string under;
        switch (destination(dest, under)) {
        case Place::kTemp:
            continue;
        case Place::kOutside:
            refusals.add("puts files outside the game's folder", dest);
            continue;
        case Place::kComputed:
            refusals.add("puts files where it works out as it runs", dest);
            continue;
        case Place::kApp:
            break;
        }
        const std::string key = normalizeArchiveName(under);
        const auto [it, added] = byName.try_emplace(key, Chosen{under, static_cast<size_t>(location)});
        if (added) {
            order.push_back(key);
        } else if (it->second.location != static_cast<size_t>(location)) {
            // The compiler keeps one copy of the same bytes, so two locations are two files.
            refusals.add("puts different files in one place, as choices made while it runs decide", dest);
        }
    }
    if (!readable)
        return Error::fail(damaged);

    // The flags of the file locations chosen, for encryption.
    for (const auto &key : order) {
        const uint8_t *entry = &locations[byName.at(key).location * layout.location];
        if (bit(entry + layout.locationFlags, layout.chunkEncryptedBit))
            refusals.add("keeps its files encrypted");
    }
    if (!refusals.empty())
        return Error::fail(_where + " is an installer that " + refusals.why() + ", which Reluva can't do for it");
    if (order.empty())
        return Error::fail(_where + " is an installer that puts no files in the game's folder");
    if (order.size() > maxFiles)
        return Error::fail(_where + " has more than " + std::to_string(maxFiles) + " files");

    uint64_t total = 0;
    for (const auto &key : order) {
        const Chosen &chosen = byName.at(key);
        const uint8_t *entry = &locations[chosen.location * layout.location];
        Location l;
        l.start = layout.wideStart ? le64(entry + 8) : le32(entry + 8);
        l.offset = le64(entry + layout.locationSizes);
        l.size = le64(entry + layout.locationSizes + 8);
        l.packed = le64(entry + layout.locationSizes + 16);
        l.hash.assign(entry + layout.locationHash, entry + layout.locationHash + layout.hashSize);
        const uint8_t *flags = entry + layout.locationFlags;
        l.compressed = bit(flags, layout.compressedBit);
        l.calls = bit(flags, layout.callBit);
        if (l.offset > maxFileBytes || l.size > maxFileBytes - l.offset)
            return Error::fail(_where + ": " + chosen.name + " is too large to unpack");
        if (l.size > maxTotalBytes - total)
            return Error::fail(_where + " is too large to unpack");
        total += l.size;
        _files.push_back({chosen.name, l.size});
        _locations.push_back(std::move(l));
    }
    // In chunk order, so that read() unpacks each chunk once.
    std::vector<size_t> sorted(_files.size());
    for (size_t i = 0; i < sorted.size(); ++i)
        sorted[i] = i;
    std::stable_sort(sorted.begin(), sorted.end(), [&](size_t a, size_t b) {
        return std::pair(_locations[a].start, _locations[a].offset) <
               std::pair(_locations[b].start, _locations[b].offset);
    });
    std::vector<File> filesSorted;
    std::vector<Location> locationsSorted;
    for (const size_t i : sorted) {
        filesSorted.push_back(std::move(_files[i]));
        locationsSorted.push_back(std::move(_locations[i]));
    }
    _files = std::move(filesSorted);
    _locations = std::move(locationsSorted);
    if (Error e = unpack(in, [](size_t, std::vector<uint8_t> &) { return Error::success(); })) {
        _files.clear();
        _locations.clear();
        return e;
    }
    return Error::success();
}

Error InnoInstaller::read(const std::function<Error(size_t, std::vector<uint8_t> &)> &each) const {
    std::ifstream in(_path, std::ios::binary | std::ios::ate);
    if (!in)
        return Error::fail("Can't read " + _where);
    if (static_cast<uint64_t>(in.tellg()) != _fileSize)
        return Error::fail(_where + " has changed since it was checked");
    return unpack(in, each);
}

} // namespace reluva
