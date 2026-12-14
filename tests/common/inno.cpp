// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_archive.h"
#include "common/content_package.h"
#include "common/inno.h"
#include "common/sha1.h"
#include "common/sha256.h"
#include "common/text.h"
#include "common/zip.h"

#include "tests/support/content_fixture.h"
#include "tests/support/program_writer.h"

#include <lzma.h>

#include <array>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace reluva;
using namespace reluva::test;

namespace {

// Installers made here as each Inno Setup version lays them out
// (docs/common/inno.md), one SetupID each.
enum Version {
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
    kVersionCount,
};

// The SetupID's version, the header's Strings and fixed part, where its
// CompressMethod and Options are.
struct HeaderShape {
    const char *id;
    uint8_t strings;
    uint16_t fixed;
    uint16_t compress;
    uint16_t options;
};

const std::array<HeaderShape, kVersionCount> kShapes = {{
    {"5.5.0", 27, 160, 141, 154},
    {"5.5.6", 28, 160, 141, 154},
    {"5.5.7", 28, 157, 138, 151},
    {"6.0.0", 30, 167, 148, 161},
    {"6.1.0", 30, 167, 148, 161},
    {"6.3.0", 32, 166, 148, 159},
    {"6.4.0.1", 32, 177, 160, 171},
    {"6.4.2", 33, 177, 160, 171},
    {"6.4.3", 33, 177, 160, 171},
    {"6.5.0", 34, 133, 116, 127},
    {"6.5.2", 34, 141, 124, 135},
    {"6.6.0", 34, 149, 132, 143},
    {"6.6.1", 34, 150, 133, 144},
    {"6.7.0", 39, 162, 143, 154},
    {"7.0.0.1", 39, 162, 143, 154},
    {"7.0.0.3", 39, 166, 147, 158},
    {"7.1.1", 38, 166, 147, 158},
}};

void set16(std::vector<uint8_t> &v, size_t at, uint32_t x) {
    v[at] = static_cast<uint8_t>(x);
    v[at + 1] = static_cast<uint8_t>(x >> 8);
}

void set32(std::vector<uint8_t> &v, size_t at, uint32_t x) {
    for (int i = 0; i < 4; ++i)
        v[at + i] = static_cast<uint8_t>(x >> (8 * i));
}

void set64(std::vector<uint8_t> &v, size_t at, uint64_t x) {
    for (int i = 0; i < 8; ++i)
        v[at + i] = static_cast<uint8_t>(x >> (8 * i));
}

void add32(std::vector<uint8_t> &v, uint32_t x) {
    v.resize(v.size() + 4);
    set32(v, v.size() - 4, x);
}

void addBytes(std::vector<uint8_t> &v, std::string_view s) {
    v.insert(v.end(), s.begin(), s.end());
}

void setBit(std::vector<uint8_t> &v, size_t at, unsigned bit) {
    v[at + bit / 8] |= static_cast<uint8_t>(1 << (bit % 8));
}

// A MinVersion and OnlyBelowVersion: each a 9x version, an NT version
// (major, minor, build) and its service pack.
struct Versions {
    uint32_t minimum = 6u << 24 | 1u << 16; // Windows 7
    uint16_t minimumPack = 0;
    uint32_t below = 0;
    uint16_t belowPack = 0;

    void write(std::vector<uint8_t> &fixed, size_t at) const {
        set32(fixed, at + 4, minimum);
        set16(fixed, at + 8, minimumPack);
        set32(fixed, at + 14, below);
        set16(fixed, at + 18, belowPack);
    }
};

// Components, Tasks and Languages, and the versions an entry is for.
struct When {
    std::string components{};
    std::string tasks{};
    std::string languages{};
    Versions versions{};
};

struct FileSpec {
    std::string dest;
    std::string bytes;
    When when{};
    std::vector<unsigned> options{}; // bits of the file entry's Options
    int location = -2;               // -2 one of its own; -1 none (external); else that file's
    uint8_t type = 0;                // 1 the uninstaller
    std::optional<int32_t> stored{}; // the location as stored, whatever it is
};

struct ComponentSpec {
    std::string name;
    std::string types;
    Versions versions{};
    std::string languages{};
};

struct TaskSpec {
    std::string name;
    std::string components;
    uint32_t level = 0;
    bool unchecked = false;
    Versions versions{};
};

struct Spec {
    Version version = k7101;
    bool unicode = true;
    uint8_t method = 4; // 0 stored, 1 zlib, 2 bzip2, 3 LZMA, 4 LZMA2
    bool solid = false;
    bool compressBlocks = true;
    bool password = false;
    bool encryptedFlag = false; // the header's, to 6.4
    uint8_t encryptionUse = 0;  // 6.5 on: 1 the files, 2 everything
    bool chunksEncrypted = false;
    bool code = false;
    bool spanning = false;
    std::vector<std::string> languages{"english"};
    std::vector<std::string> types;
    std::vector<ComponentSpec> components;
    std::vector<TaskSpec> tasks;
    std::vector<FileSpec> files;
    std::vector<When> registry;
    std::vector<When> ini;
    std::vector<When> deletions;
    std::vector<When> runs;
};

// Encodes UTF-8 as the installer keeps a String: UTF-16, or Windows-1252.
std::string stored(std::string_view s, bool unicode) {
    std::string out;
    for (size_t i = 0; i < s.size();) {
        const uint32_t c = text::nextUtf8(s, i);
        if (unicode) {
            out += static_cast<char>(c & 0xff);
            out += static_cast<char>(c >> 8);
        } else {
            out += static_cast<char>(text::toWindows1252(c));
        }
    }
    return out;
}

struct Record {
    std::vector<std::string> strings;
    std::vector<std::string> ansi;
    std::vector<uint8_t> fixed;
};

void addRecord(std::vector<uint8_t> &out, const Record &r, bool unicode) {
    for (const auto &s : r.strings) {
        const std::string bytes = stored(s, unicode);
        add32(out, static_cast<uint32_t>(bytes.size()));
        addBytes(out, bytes);
    }
    for (const auto &s : r.ansi) {
        add32(out, static_cast<uint32_t>(s.size()));
        addBytes(out, s);
    }
    out.insert(out.end(), r.fixed.begin(), r.fixed.end());
}

Record record(size_t strings, size_t ansi, size_t fixed) {
    return {std::vector<std::string>(strings), std::vector<std::string>(ansi), std::vector<uint8_t>(fixed)};
}

std::vector<uint8_t> lzma(const std::string &data, bool two) {
    lzma_options_lzma options{};
    lzma_lzma_preset(&options, 6);
    options.dict_size = 1 << 16;
    const std::array<lzma_filter, 2> filters{
        {{two ? LZMA_FILTER_LZMA2 : LZMA_FILTER_LZMA1, &options}, {LZMA_VLI_UNKNOWN, nullptr}}};
    std::array<uint8_t, 5> props{};
    lzma_filter filter = filters[0];
    lzma_properties_encode(&filter, props.data());
    std::vector<uint8_t> out(props.begin(), props.begin() + (two ? 1 : 5));
    std::vector<uint8_t> packed(data.size() + data.size() / 2 + 1024);
    size_t used = 0;
    lzma_raw_buffer_encode(filters.data(), nullptr, reinterpret_cast<const uint8_t *>(data.data()), data.size(),
                           packed.data(), &used, packed.size());
    out.insert(out.end(), packed.begin(), packed.begin() + static_cast<ptrdiff_t>(used));
    return out;
}

// bzip2 -9 of "alpha\r\nbeta\r\n", the only bytes a bzip2 chunk is made of here.
const std::vector<uint8_t> kBzip2 = {
    0x42, 0x5a, 0x68, 0x39, 0x31, 0x41, 0x59, 0x26, 0x53, 0x59, 0x27, 0x0e, 0x1b, 0x06, 0x00, 0x00, 0x03,
    0x41, 0x80, 0x00, 0x12, 0x32, 0x44, 0x44, 0x00, 0x20, 0x00, 0x31, 0x06, 0x4c, 0x40, 0xd0, 0x34, 0x7a,
    0x92, 0xa9, 0x1b, 0x89, 0x8c, 0x3c, 0x5d, 0xc9, 0x14, 0xe1, 0x42, 0x40, 0x9c, 0x38, 0x6c, 0x18,
};

std::vector<uint8_t> compress(uint8_t method, const std::string &data) {
    switch (method) {
    case 1: {
        // zlib's header, deflate's stored blocks, the Adler-32.
        std::vector<uint8_t> out{0x78, 0x01};
        size_t at = 0;
        do {
            const size_t n = std::min<size_t>(65535, data.size() - at);
            out.push_back(at + n == data.size() ? 1 : 0);
            out.push_back(static_cast<uint8_t>(n));
            out.push_back(static_cast<uint8_t>(n >> 8));
            out.push_back(static_cast<uint8_t>(~n));
            out.push_back(static_cast<uint8_t>(~n >> 8));
            addBytes(out, std::string_view(data).substr(at, n));
            at += n;
        } while (at < data.size());
        uint32_t a = 1;
        uint32_t b = 0;
        for (const char c : data) {
            a = (a + static_cast<uint8_t>(c)) % 65521;
            b = (b + a) % 65521;
        }
        for (const uint32_t x : {b >> 8, b, a >> 8, a})
            out.push_back(static_cast<uint8_t>(x));
        return out;
    }
    case 2:
        CHECK(data == "alpha\r\nbeta\r\n");
        return kBzip2;
    case 3:
    case 4:
        return lzma(data, method == 4);
    default:
        return {data.begin(), data.end()};
    }
}

// Setup's call transform, as its compiler applies it to each 64 KiB: a
// CALL's or JMP's relative target made absolute.
std::string transformCalls(std::string data) {
    for (size_t from = 0; from < data.size(); from += 65536) {
        const size_t size = std::min<size_t>(65536, data.size() - from);
        if (size < 5)
            continue;
        auto *b = reinterpret_cast<uint8_t *>(&data[from]);
        for (size_t i = 0; i < size - 4;) {
            if (b[i] != 0xe8 && b[i] != 0xe9) {
                ++i;
                continue;
            }
            ++i;
            if (b[i + 3] == 0 || b[i + 3] == 0xff) {
                const uint32_t rel = uint32_t(b[i]) | uint32_t(b[i + 1]) << 8 | uint32_t(b[i + 2]) << 16;
                const uint32_t abs = rel + static_cast<uint32_t>(from + i + 4);
                if (rel & 0x800000)
                    b[i + 3] = static_cast<uint8_t>(~b[i + 3]);
                b[i] = static_cast<uint8_t>(abs);
                b[i + 1] = static_cast<uint8_t>(abs >> 8);
                b[i + 2] = static_cast<uint8_t>(abs >> 16);
            }
            i += 4;
        }
    }
    return data;
}

std::vector<uint8_t> hashOf(const std::string &data, bool sha256) {
    if (!sha256) {
        Sha1 sha;
        sha.update(data.data(), data.size());
        const auto d = sha.digest();
        return {d.begin(), d.end()};
    }
    Sha256 sha;
    sha.update(data.data(), data.size());
    const std::string hex = sha.hexDigest();
    std::vector<uint8_t> out;
    for (size_t i = 0; i < hex.size(); i += 2)
        out.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    return out;
}

// A block of the setup data: compressed with LZMA unless not, in pieces of 4,096 after their CRC-32s.
std::vector<uint8_t> block(const std::vector<uint8_t> &data, bool compressed, bool wide) {
    const std::string text(data.begin(), data.end());
    const std::vector<uint8_t> body = compressed ? lzma(text, false) : data;
    std::vector<uint8_t> pieces;
    for (size_t at = 0; at < body.size(); at += 4096) {
        const size_t n = std::min<size_t>(4096, body.size() - at);
        add32(pieces, crc32(&body[at], n));
        pieces.insert(pieces.end(), body.begin() + static_cast<ptrdiff_t>(at),
                      body.begin() + static_cast<ptrdiff_t>(at + n));
    }
    std::vector<uint8_t> header(wide ? 9 : 5);
    if (wide)
        set64(header, 0, pieces.size());
    else
        set32(header, 0, static_cast<uint32_t>(pieces.size()));
    header.back() = compressed ? 1 : 0;
    std::vector<uint8_t> out;
    add32(out, crc32(header.data(), header.size()));
    out.insert(out.end(), header.begin(), header.end());
    out.insert(out.end(), pieces.begin(), pieces.end());
    return out;
}

constexpr size_t kTableAt = 0x400;

// Where in the installer build() put things, for tests that change them.
struct Built {
    std::vector<uint8_t> bytes;
    size_t setupAt = 0;
    size_t entriesAt = 0;   // the first block's
    size_t locationsAt = 0; // the second block's
    size_t chunksAt = 0;
};

Built build(const Spec &s) {
    const Version v = s.version;
    const HeaderShape &shape = kShapes[v];
    const bool u = s.unicode;
    const bool sha256 = v >= k6401;
    const bool byteLevels = v >= k6700;

    // The files' bytes: each in a chunk of its own, or all in one.
    struct Location {
        std::string data;
        size_t chunk = 0;
        uint64_t offset = 0;
        bool calls = false;
    };
    std::vector<Location> locations;
    std::vector<int> fileLocation;
    for (const auto &f : s.files) {
        if (f.location == -2) {
            Location l;
            l.calls = f.dest.ends_with(".dll");
            l.data = f.bytes;
            fileLocation.push_back(static_cast<int>(locations.size()));
            locations.push_back(l);
        } else {
            fileLocation.push_back(f.location < 0 ? -1 : fileLocation[static_cast<size_t>(f.location)]);
        }
    }
    std::vector<std::string> chunkData;
    for (auto &l : locations) {
        const std::string data = l.calls ? transformCalls(l.data) : l.data;
        if (!s.solid || chunkData.empty())
            chunkData.emplace_back();
        l.chunk = chunkData.size() - 1;
        l.offset = chunkData.back().size();
        chunkData.back() += data;
    }
    Built out;
    out.bytes = program(0x600);
    out.chunksAt = out.bytes.size();
    std::vector<std::pair<uint64_t, uint64_t>> chunks; // start, packed size
    for (const auto &data : chunkData) {
        const auto packed = compress(s.method, data);
        chunks.emplace_back(out.bytes.size() - out.chunksAt, packed.size());
        addBytes(out.bytes, std::string_view("zlb\x1a", 4));
        out.bytes.insert(out.bytes.end(), packed.begin(), packed.end());
    }

    std::vector<uint8_t> entries;
    const size_t lead = u ? 0 : 32;
    Record header = record(shape.strings, 4, shape.fixed + lead);
    if (s.code)
        header.ansi[3] = "IFPS";
    const bool keys = v >= k6500;
    const std::vector<size_t> counts = {s.languages.size(), 1, 1, s.types.size(), s.components.size(),
                                        s.tasks.size(),     1};
    std::vector<size_t> all = counts;
    if (keys)
        all.push_back(1);
    for (const size_t n : {s.files.size() + 1, locations.size(), size_t(1), s.ini.size(), s.registry.size(),
                           s.deletions.size(), size_t(1), s.runs.size(), size_t(1)})
        all.push_back(n);
    for (size_t i = 0; i < all.size(); ++i)
        set32(header.fixed, lead + i * 4, static_cast<uint32_t>(all[i]));
    header.fixed[lead + shape.compress] = s.method;
    if (s.password)
        setBit(header.fixed, lead + shape.options, v >= k6401 ? 6 : 10);
    if (s.encryptedFlag)
        setBit(header.fixed, lead + shape.options, v >= k6401 ? 31 : v >= k6000 ? 36 : 37);
    addRecord(entries, header, u);

    for (const auto &name : s.languages) {
        Record r = v >= k6600 ? record(4, 4, 19) : record(6, 4, u ? 21 : 25);
        r.strings[0] = name;
        addRecord(entries, r, u);
    }
    addRecord(entries, record(2, 0, 4), u); // a custom message
    addRecord(entries, record(0, 1, 0), u); // a permission
    for (size_t i = 0; i < s.types.size(); ++i) {
        Record r = record(4, 0, 30);
        r.strings[0] = s.types[i];
        Versions().write(r.fixed, 0);
        addRecord(entries, r, u);
    }
    for (const auto &c : s.components) {
        Record r = record(5, 0, byteLevels ? 39 : 42);
        r.strings = {c.name, "", c.types, c.languages, ""};
        c.versions.write(r.fixed, byteLevels ? 10 : 13);
        addRecord(entries, r, u);
    }
    for (const auto &t : s.tasks) {
        Record r = record(6, 0, byteLevels ? 23 : 26);
        r.strings[0] = t.name;
        r.strings[3] = t.components;
        if (byteLevels)
            r.fixed[0] = static_cast<uint8_t>(t.level);
        else
            set32(r.fixed, 0, t.level);
        t.versions.write(r.fixed, byteLevels ? 2 : 5);
        r.fixed[byteLevels ? 22 : 25] = t.unchecked ? 2 : 0;
        addRecord(entries, r, u);
    }
    Record dir = record(7, 0, 27);
    dir.strings[0] = "{app}\\empty";
    addRecord(entries, dir, u);
    if (keys)
        addRecord(entries, record(3, 0, 0), u);

    const auto fileRecord = [&](const FileSpec &f, int location) {
        const bool later = v >= k6500;
        const size_t fixed = v >= k7003 ? 81 : v >= k6700 ? 80 : later ? 77 : 43;
        Record r = record(later ? 15 : 10, later ? 1 : 0, fixed);
        r.strings[0] = "C:\\mod\\x";
        r.strings[1] = f.dest;
        r.strings[4] = f.when.components;
        r.strings[5] = f.when.tasks;
        r.strings[6] = f.when.languages;
        f.when.versions.write(r.fixed, later ? 33 : 0);
        set32(r.fixed, later ? 53 : 20, static_cast<uint32_t>(location));
        for (const unsigned b : f.options)
            setBit(r.fixed, v >= k7003 ? 72 : later ? 71 : 38, b);
        r.fixed[fixed - 1] = f.type;
        return r;
    };
    // The uninstaller first, as the compiler puts it.
    FileSpec uninstaller;
    uninstaller.type = 1;
    addRecord(entries, fileRecord(uninstaller, -1), u);
    for (size_t i = 0; i < s.files.size(); ++i)
        addRecord(entries, fileRecord(s.files[i], s.files[i].stored.value_or(fileLocation[i])), u);
    Record icon = record(13, 0, v >= k6100 ? 48 : 32);
    icon.strings[0] = "{group}\\Mod";
    addRecord(entries, icon, u);
    const auto entry = [&](const When &w, size_t strings, size_t fixed, size_t components, const std::string &name) {
        Record r = record(strings, 0, fixed);
        r.strings[0] = name;
        r.strings[components] = w.components;
        r.strings[components + 1] = w.tasks;
        r.strings[components + 2] = w.languages;
        w.versions.write(r.fixed, 0);
        addRecord(entries, r, u);
    };
    for (const auto &w : s.ini)
        entry(w, 10, 21, 4, "{app}\\mod.ini");
    for (const auto &w : s.registry)
        entry(w, 9, v >= k7003 ? 30 : 29, 3, "Software\\Mod");
    for (const auto &w : s.deletions)
        entry(w, 7, 21, 1, "{app}\\old.txt");
    entry({}, 7, 21, 1, "{app}\\made.txt"); // an uninstall delete
    const size_t runStrings = v >= k7001 ? 14 : 13;
    const size_t runFixed = v >= k7003 ? 28 : 27;
    for (const auto &w : s.runs)
        entry(w, runStrings, runFixed, 7, "{app}\\setup.exe");
    entry({}, runStrings, runFixed, 7, "{app}\\unsetup.exe"); // an uninstall run
    addBytes(entries, "images and DLLs");

    std::vector<uint8_t> locationBlock;
    for (const auto &l : locations) {
        const size_t size = v >= k6502 ? 89 : v >= k6403 ? 85 : v >= k6401 ? 87 : v >= k6300 ? 75 : 74;
        std::vector<uint8_t> r(size);
        const bool wideStart = v >= k6502;
        if (wideStart)
            set64(r, 8, chunks[l.chunk].first);
        else
            set32(r, 8, static_cast<uint32_t>(chunks[l.chunk].first));
        const size_t sizes = wideStart ? 16 : 12;
        set64(r, sizes, l.offset);
        set64(r, sizes + 8, l.data.size());
        set64(r, sizes + 16, chunks[l.chunk].second);
        const auto hash = hashOf(l.data, sha256);
        std::copy(hash.begin(), hash.end(), r.begin() + static_cast<ptrdiff_t>(wideStart ? 40 : 36));
        const size_t flags = wideStart ? 88 : sha256 ? 84 : 72;
        const bool oneByte = v >= k6403;
        if (l.calls)
            setBit(r, flags, oneByte ? 2 : 4);
        if (s.chunksEncrypted)
            setBit(r, flags, oneByte ? 3 : 6);
        if (s.method != 0)
            setBit(r, flags, oneByte ? 4 : 7);
        locationBlock.insert(locationBlock.end(), r.begin(), r.end());
    }

    out.setupAt = out.bytes.size();
    std::string id = std::string("Inno Setup Setup Data (") + shape.id + ")";
    if (u && v < k6300)
        id += " (u)";
    std::vector<uint8_t> setup(64);
    std::copy(id.begin(), id.end(), setup.begin());
    if (v >= k6500) {
        std::vector<uint8_t> encryption(49);
        encryption[0] = s.encryptionUse;
        add32(setup, crc32(encryption.data(), encryption.size()));
        setup.insert(setup.end(), encryption.begin(), encryption.end());
    }
    out.entriesAt = out.setupAt + setup.size();
    const auto first = block(entries, s.compressBlocks, v >= k6700);
    setup.insert(setup.end(), first.begin(), first.end());
    out.locationsAt = out.setupAt + setup.size();
    const auto second = block(locationBlock, s.compressBlocks, v >= k6700);
    setup.insert(setup.end(), second.begin(), second.end());
    out.bytes.insert(out.bytes.end(), setup.begin(), setup.end());

    // The loader's offset table, among its resources.
    std::vector<uint8_t> table(64);
    addBytes(table, "");
    std::copy_n(reinterpret_cast<const uint8_t *>("rDlPtS\xcd\xe6\xd7\x7b\x0b\x2a"), 12, table.begin());
    const uint64_t chunksAt = s.spanning ? 0 : out.chunksAt;
    if (v >= k6500) {
        set32(table, 12, 2);
        set64(table, 40, out.setupAt);
        set64(table, 48, chunksAt);
        set32(table, 60, crc32(table.data(), 60));
    } else {
        table.resize(44);
        set32(table, 12, 1);
        set32(table, 32, static_cast<uint32_t>(out.setupAt));
        set32(table, 36, static_cast<uint32_t>(chunksAt));
        set32(table, 40, crc32(table.data(), 40));
    }
    std::copy(table.begin(), table.end(), out.bytes.begin() + kTableAt);
    return out;
}

using Files = std::map<std::string, std::string>;

std::string unpack(const std::filesystem::path &path, Files &out, size_t files = 100, uint64_t fileBytes = 1 << 20,
                   uint64_t totalBytes = 1 << 20) {
    const auto kind = findContentArchive(path);
    if (kind.format != ContentArchiveFormat::kInno)
        return "not found";
    InnoInstaller inno;
    if (Error e = inno.open(path, kind.offset, files, fileBytes, totalBytes))
        return e.message;
    Files got;
    if (Error e = inno.read([&](size_t index, std::vector<uint8_t> &bytes) {
            got[inno.files().at(index).name] = std::string(bytes.begin(), bytes.end());
            return Error::success();
        }))
        return e.message;
    for (const auto &f : inno.files())
        CHECK(f.size == got[f.name].size());
    out = std::move(got);
    return "";
}

std::string run(const std::filesystem::path &tmp, const Spec &s, Files &out, size_t files = 100,
                uint64_t fileBytes = 1 << 20, uint64_t totalBytes = 1 << 20) {
    return unpack(put(tmp / "Mod.exe", build(s).bytes), out, files, fileBytes, totalBytes);
}

std::string run(const std::filesystem::path &tmp, const Spec &s) {
    Files ignored;
    return run(tmp, s, ignored);
}

std::string refused(const std::string &what) {
    return "Mod.exe is an installer that " + what + ", which Reluva can't do for it";
}

// A program's bytes: calls and jumps each way, some past what a 24-bit
// offset holds, one across a 64 KiB buffer's end, a high byte that isn't
// 00 or FF.
std::string machineCode(size_t size) {
    std::string out = "MZ";
    uint32_t seed = 1;
    while (out.size() < size) {
        seed = seed * 1103515245 + 12345;
        const uint32_t pick = seed >> 16;
        if (pick % 5 == 0) {
            out += static_cast<char>(pick & 1 ? 0xe8 : 0xe9);
            const auto rel = static_cast<int32_t>(pick % 3 == 0 ? 0x900000 : pick % 2001) - 1000;
            for (int i = 0; i < 4; ++i)
                out += static_cast<char>(static_cast<uint32_t>(rel) >> (8 * i));
        } else {
            out += static_cast<char>(pick);
        }
    }
    out.resize(size);
    out[65534] = static_cast<char>(0xe8);
    out[100] = static_cast<char>(0xe8);
    out[104] = 0x12;
    // A call in the last 5 bytes there are.
    std::fill(out.end() - 9, out.end() - 5, static_cast<char>(0x90));
    out[size - 5] = static_cast<char>(0xe8);
    out[size - 1] = 0;
    return out;
}

Spec basic(Version v, bool unicode = true) {
    Spec s;
    s.version = v;
    s.unicode = unicode;
    s.files = {{"{app}\\Data\\Cars\\car.viv", "viv-data", {}, {}},
               {"{app}\\tool.dll", machineCode(140000), {}, {}},
               {"{app}\\Readme.txt", "read me", {}, {}}};
    return s;
}

void testVersions(const std::filesystem::path &tmp) {
    for (int v = 0; v < kVersionCount; ++v) {
        for (const bool unicode : {true, false}) {
            if (!unicode && v > k5507)
                continue;
            Spec s = basic(static_cast<Version>(v), unicode);
            // Every compressor in turn, solid and not.
            s.method = static_cast<uint8_t>(v % 5 == 2 ? 3 : v % 5);
            s.solid = v % 2 == 1;
            s.languages = {"english", "deutsch"};
            Files got;
            const std::string why = run(tmp, s, got, 100, 1 << 20, 1 << 20);
            CHECK(why.empty());
            CHECK(got.size() == 3 && got["Data/Cars/car.viv"] == "viv-data" && got["Readme.txt"] == "read me" &&
                  got["tool.dll"] == machineCode(140000));
            // Its blocks stored, not compressed.
            s.compressBlocks = false;
            CHECK(run(tmp, s, got).empty());
        }
    }
    // bzip2, and two files in one chunk.
    for (const Version v : {k5500, k6401, k7101}) {
        Spec s;
        s.version = v;
        s.method = 2;
        s.solid = true;
        s.files = {{"{app}\\a.txt", "alpha\r\n", {}, {}}, {"{app}\\b.txt", "beta\r\n", {}, {}}};
        Files got;
        CHECK(run(tmp, s, got).empty());
        CHECK((got == Files{{"a.txt", "alpha\r\n"}, {"b.txt", "beta\r\n"}}));
    }
    // Windows-1252 and UTF-16 names.
    for (const bool unicode : {true, false}) {
        Spec s = basic(k5507, unicode);
        s.files = {{"{app}\\Données\\été.txt", "x", {}, {}}};
        Files got;
        CHECK(run(tmp, s, got).empty());
        CHECK((got == Files{{"Données/été.txt", "x"}}));
    }
}

void testFound(const std::filesystem::path &tmp) {
    using Kind = ContentArchiveKind;
    const Built b = build(basic(k6401));
    CHECK((findContentArchive(put(tmp / "a.exe", b.bytes)) == Kind{ContentArchiveFormat::kInno, kTableAt}));
    CHECK((findContentArchive(put(tmp / "b.exe", build(basic(k6500)).bytes)) ==
           Kind{ContentArchiveFormat::kInno, kTableAt}));
    // Its CRC no longer matching, an ID without a table, a version of table that isn't.
    auto crc = b.bytes;
    crc[kTableAt + 33] ^= 1;
    CHECK((findContentArchive(put(tmp / "c.exe", crc)) == Kind{ContentArchiveFormat::kProgram, 0}));
    auto version = b.bytes;
    set32(version, kTableAt + 12, 3);
    CHECK((findContentArchive(put(tmp / "d.exe", version)) == Kind{ContentArchiveFormat::kProgram, 0}));
    // Only in the program's sections: one past them isn't a table of its own.
    auto past = program(0x600);
    std::copy(b.bytes.begin() + kTableAt, b.bytes.begin() + kTableAt + 44, past.begin() + 0x5e0);
    CHECK((findContentArchive(put(tmp / "e.exe", join(past, std::vector<uint8_t>(64)))) ==
           Kind{ContentArchiveFormat::kProgram, 0}));
    // Across two of the steps it's looked for in, and after an ID that isn't one.
    auto across = program(0x200000);
    std::copy(b.bytes.begin() + kTableAt, b.bytes.begin() + kTableAt + 12, across.begin() + 0x1000);
    std::copy(b.bytes.begin() + kTableAt, b.bytes.begin() + kTableAt + 44, across.begin() + 0x100000 - 20);
    CHECK((findContentArchive(put(tmp / "f.exe", across)) == Kind{ContentArchiveFormat::kInno, 0x100000 - 20}));
    InnoInstaller inno;
    CHECK(inno.open(tmp / "a.exe", 0x200, 100, 100, 100).message == "a.exe isn't an Inno Setup installer");
    CHECK(inno.open(tmp / "a.exe", 1 << 20, 100, 100, 100).message == "a.exe isn't an Inno Setup installer");
    CHECK(inno.open(tmp / "missing.exe", kTableAt, 100, 100, 100).message == "Can't read missing.exe");
    CHECK(isInnoTable(&b.bytes[kTableAt], 44));
    CHECK(!isInnoTable(&b.bytes[kTableAt], 43));
    const auto v2 = build(basic(k6500)).bytes;
    CHECK(isInnoTable(&v2[kTableAt], 64));
    CHECK(!isInnoTable(&v2[kTableAt], 63));
    // Each version's CRC covers the rest of its table.
    for (auto table : {std::vector<uint8_t>(b.bytes.begin() + kTableAt, b.bytes.begin() + kTableAt + 64),
                       std::vector<uint8_t>(v2.begin() + kTableAt, v2.begin() + kTableAt + 64)}) {
        table[20] ^= 1;
        CHECK(!isInnoTable(table.data(), table.size()));
    }
}

void testChoices(const std::filesystem::path &tmp) {
    Spec s;
    s.languages = {"en", "de"};
    s.types = {"full", "compact", "custom"};
    s.components = {{"main", "full,compact,custom"},
                    {"extra", "compact,FULL"},
                    {"opt", "custom"},
                    {"main\\sub", "full"},
                    {"other", ""}};
    s.tasks = {{"t1", ""},        {"t2", "", 0, true},      {"t1\\child", "", 1},    {"opttask", "opt"},
               {"hidden", "opt"}, {"hidden\\child", "", 1}, {"t3", "main and extra"}};
    s.files = {{"{app}\\main.txt", "main", {"main"}, {}},
               {"{app}\\extra.txt", "extra", {"Extra"}, {}},
               {"{app}\\opt.txt", "opt", {"opt"}, {}},
               {"{app}\\sub.txt", "sub", {"main\\sub"}, {}},
               {"{app}\\other.txt", "other", {"other"}, {}},
               {"{app}\\t1.txt", "t1", {"", "t1"}, {}},
               {"{app}\\t2.txt", "t2", {"", "t2"}, {}},
               {"{app}\\child.txt", "child", {"", "t1\\child"}, {}},
               {"{app}\\opttask.txt", "opttask", {"", "opttask"}, {}},
               {"{app}\\hiddenchild.txt", "hc", {"", "hidden\\child"}, {}},
               {"{app}\\t3.txt", "t3", {"", "t3"}, {}},
               {"{app}\\expr.txt", "expr", {"main and not (opt or other)", "t1 and not t2"}, {}},
               {"{app}\\list.txt", "list", {"opt other main"}, {}},
               {"{app}\\or.txt", "or", {"opt or other"}, {}},
               {"{app}\\true.txt", "true", {"true and not false"}, {}},
               {"{app}\\false.txt", "false", {"false"}, {}},
               {"{app}\\en.txt", "en", {"", "", "en"}, {}},
               {"{app}\\de.txt", "de", {"", "", "DE"}, {}},
               {"{app}\\fr.txt", "fr", {"", "", "fr"}, {}},
               {"{app}\\both.txt", "both", {"", "", "en and de"}, {}}};
    Files got;
    CHECK(run(tmp, s, got).empty());
    CHECK((got == Files{{"main.txt", "main"},
                        {"extra.txt", "extra"},
                        {"sub.txt", "sub"},
                        {"t1.txt", "t1"},
                        {"child.txt", "child"},
                        {"t3.txt", "t3"},
                        {"expr.txt", "expr"},
                        {"list.txt", "list"},
                        {"true.txt", "true"},
                        {"en.txt", "en"},
                        {"de.txt", "de"}}));
    // With no types, no component is chosen.
    Spec none = s;
    none.types.clear();
    CHECK(run(tmp, none, got).empty());
    CHECK(!got.contains("main.txt") && got.contains("t1.txt"));
    // Expressions it can't read: damage, as the compiler wouldn't write them.
    for (const std::string bad : {"main and", "(main", "main)", "main +", "not", "and main", "main or"}) {
        Spec b;
        b.components = {{"main", ""}};
        b.files = {{"{app}\\a.txt", "a", {bad}, {}}};
        CHECK(run(tmp, b) == "Mod.exe is a damaged Inno Setup installer");
    }
    Spec badLanguage;
    badLanguage.files = {{"{app}\\a.txt", "a", {"", "", "en("}, {}}};
    CHECK(run(tmp, badLanguage) == "Mod.exe is a damaged Inno Setup installer");
    // Windows versions: as on Windows 10 22H2.
    const auto onWindows10 = [&](Versions versions) {
        Spec w;
        w.files = {{"{app}\\a.txt", "a", {}, {}}, {"{app}\\b.txt", "b", {"", "", "", versions}, {}}};
        Files files;
        CHECK(run(tmp, w, files).empty());
        return files.contains("b.txt");
    };
    const uint32_t w10 = 10u << 24;
    CHECK(onWindows10({}));
    CHECK(!onWindows10({0}));
    CHECK(onWindows10({w10 | 19045}));
    CHECK(!onWindows10({w10 | 19046}));
    CHECK(!onWindows10({w10 | 19045, 1}));
    CHECK(onWindows10({w10 - (1 << 16) + 19045, 1}));
    CHECK(onWindows10({6u << 24, 0, w10 | 19046}));
    CHECK(!onWindows10({6u << 24, 0, w10 | 19045}));
    CHECK(onWindows10({6u << 24, 0, w10 | 19045, 1}));
    CHECK(!onWindows10({6u << 24, 0, w10}));
    CHECK(onWindows10({6u << 24, 0, w10, 1}));
    CHECK(onWindows10({6u << 24, 0, w10 | 1u << 16}));
    CHECK(!onWindows10({6u << 24, 0, w10 | 100}));
    // A task for another Windows isn't shown, nor its children.
    Spec old;
    old.tasks = {{"a", "", 0, false, {0}}, {"a\\b", "", 1}, {"c", ""}};
    old.files = {{"{app}\\b.txt", "b", {"", "a\\b"}, {}}, {"{app}\\c.txt", "c", {"", "c"}, {}}};
    CHECK(run(tmp, old, got).empty());
    CHECK((got == Files{{"c.txt", "c"}}));
    // A component for another Windows isn't chosen.
    Spec oldComponent;
    oldComponent.types = {"full"};
    oldComponent.components = {{"a", "full", {0}}, {"b", "full"}};
    oldComponent.files = {{"{app}\\a.txt", "a", {"a"}, {}}, {"{app}\\b.txt", "b", {"b"}, {}}};
    CHECK(run(tmp, oldComponent, got).empty());
    CHECK((got == Files{{"b.txt", "b"}}));
    oldComponent.version = k6600;
    CHECK(run(tmp, oldComponent, got).empty());
    CHECK((got == Files{{"b.txt", "b"}}));
    // Nor one for another language.
    Spec otherLanguage = oldComponent;
    otherLanguage.components = {{"a", "full", {}, "fr"}, {"b", "full", {}, "english"}};
    CHECK(run(tmp, otherLanguage, got).empty());
    CHECK((got == Files{{"b.txt", "b"}}));
}

void testPlaces(const std::filesystem::path &tmp) {
    const auto place = [&](const std::string &dest, Files &got) {
        Spec s;
        s.files = {{dest, "x", {}, {}}, {"{app}\\keep.txt", "k", {}, {}}};
        return run(tmp, s, got);
    };
    Files got;
    CHECK(place("{app}\\a\\.\\b\\\\c.txt", got).empty());
    CHECK(got.contains("a/b/c.txt"));
    CHECK(place("{APP}\\x.txt", got).empty() && got.contains("x.txt"));
    CHECK(place("{app}\\{{x}.txt", got).empty() && got.contains("{x}.txt"));
    CHECK(place("{tmp}\\x.txt", got).empty() && got.size() == 1);
    CHECK(place("{TMP}\\x.txt", got).empty() && got.size() == 1);
    for (const std::string outside :
         {"{sys}\\x.txt", "{app}\\..\\x.txt", "C:\\x.txt", "{{app}\\x.txt", "{{a:b}\\x.txt", "{userdocs}\\Mod\\x.txt"})
        CHECK(place(outside, got) == refused("puts files outside the game's folder (" + outside + ")"));
    for (const std::string computed :
         {"{app}\\{code:Dir}\\x.txt", "{code:Dir}\\x.txt", "{app}", "{app}\\.", "{reg", "{tmp"})
        CHECK(place(computed, got) == refused("puts files where it works out as it runs (" + computed + ")"));
}

void testRefused(const std::filesystem::path &tmp) {
    const auto one = [] {
        Spec s;
        s.files = {{"{app}\\a.txt", "a", {}, {}}};
        return s;
    };
    for (const int v : {k5500, k6000, k6401, k6500, k7003, k7101}) {
        Spec code = one();
        code.version = static_cast<Version>(v);
        code.code = true;
        CHECK(run(tmp, code) == refused("runs code of its own as it installs"));
        Spec password = one();
        password.version = static_cast<Version>(v);
        password.password = true;
        CHECK(run(tmp, password) == refused("asks for a password"));
        Spec chunks = one();
        chunks.version = static_cast<Version>(v);
        chunks.chunksEncrypted = true;
        CHECK(run(tmp, chunks) == refused("keeps its files encrypted"));
    }
    for (const int v : {k5500, k5507, k6000, k6300, k6401, k6403}) {
        Spec flag = one();
        flag.version = static_cast<Version>(v);
        flag.encryptedFlag = true;
        CHECK(run(tmp, flag) == refused("keeps its files encrypted"));
        flag.unicode = v > k5507;
        CHECK(run(tmp, flag) == refused("keeps its files encrypted"));
    }
    Spec ansiPassword = one();
    ansiPassword.version = k5506;
    ansiPassword.unicode = false;
    ansiPassword.password = true;
    CHECK(run(tmp, ansiPassword) == refused("asks for a password"));
    for (const uint8_t use : {1, 2}) {
        Spec s = one();
        s.encryptionUse = use;
        s.password = true;
        CHECK(run(tmp, s) ==
              refused(use == 1 ? "keeps its files encrypted and asks for a password" : "keeps its files encrypted"));
    }
    Spec spanning = one();
    spanning.spanning = true;
    CHECK(run(tmp, spanning) == refused("keeps its files in other files beside it"));

    // Entries, refused when they'd be processed.
    Spec entries = one();
    entries.components = {{"opt", ""}};
    entries.registry = {{}, {"opt"}};
    entries.ini = {{}, {"", "", "", Versions{0}}};
    entries.deletions = {{}};
    entries.runs = {{}, {"opt"}};
    CHECK(run(tmp, entries) == refused("writes to the registry (Software\\Mod), writes settings into files "
                                       "({app}\\mod.ini), deletes files ({app}\\old.txt) and runs programs as it "
                                       "installs ({app}\\setup.exe)"));
    for (const int v : {k6000, k7001, k7003}) {
        Spec runs = one();
        runs.version = static_cast<Version>(v);
        runs.registry = {{}};
        runs.runs = {{"", "", "fr"}, {}};
        CHECK(run(tmp, runs) == refused("writes to the registry (Software\\Mod) and runs programs as it installs "
                                        "({app}\\setup.exe)"));
    }

    // Files' options, by version.
    const auto option = [&](Version v, unsigned bit) {
        Spec s = one();
        s.version = v;
        s.files.push_back({"{app}\\b.dll", "b", {}, {bit}});
        return run(tmp, s);
    };
    for (const Version v : {k5500, k6401, k6500, k7001})
        for (const unsigned bit : {4u, 5u, 31u})
            CHECK(option(v, bit) == refused("registers files with Windows ({app}\\b.dll)"));
    for (const unsigned bit : {4u, 5u, 29u})
        CHECK(option(k7003, bit) == refused("registers files with Windows ({app}\\b.dll)"));
    CHECK(option(k7003, 28).empty());
    CHECK(option(k6500, 32) == refused("downloads files ({app}\\b.dll)"));
    CHECK(option(k6700, 33) == refused("unpacks archives as it installs ({app}\\b.dll)"));
    CHECK(option(k7003, 30) == refused("downloads files ({app}\\b.dll)"));
    CHECK(option(k7101, 31) == refused("unpacks archives as it installs ({app}\\b.dll)"));
    CHECK(option(k6403, 30).empty());
    // Not installed: deleted after installing, only for [Code], the uninstaller.
    Files got;
    for (const unsigned bit : {3u, 19u}) {
        Spec s = one();
        s.version = k6000;
        s.files.push_back({"{app}\\b.dll", "b", {}, {bit}});
        CHECK(run(tmp, s, got).empty() && got.size() == 1);
    }
    Spec uninstaller = one();
    uninstaller.files.push_back({"{app}\\b.exe", "b", {}, {}, -2, 1});
    CHECK(run(tmp, uninstaller, got).empty() && got.size() == 1);
    // A file outside it, and one that's deleted after installing outside {app} besides.
    Spec external = one();
    external.files.push_back({"{app}\\b.txt", "b", {}, {}, -1});
    external.files.push_back({"{sys}\\c.txt", "c", {}, {3}});
    CHECK(run(tmp, external) == refused("copies files from outside the installer (C:\\mod\\x)"));

    // Two files in one place: the same bytes are one file, others two.
    Spec same = one();
    same.files.push_back({"{app}\\A.TXT", "", {}, {}, 0});
    CHECK(run(tmp, same, got).empty());
    CHECK((got == Files{{"a.txt", "a"}}));
    Spec two = one();
    two.languages = {"en", "de"};
    two.files[0].when.languages = "en";
    two.files.push_back({"{app}\\a.txt", "b", {"", "", "de"}, {}});
    CHECK(run(tmp, two) ==
          refused("puts different files in one place, as choices made while it runs decide ({app}\\a.txt)"));
    two.files[1].when.languages = "fr";
    CHECK(run(tmp, two, got).empty());

    // Many reasons, and many of one.
    Spec many = one();
    many.code = true;
    many.password = true;
    for (int i = 0; i < 5; ++i)
        many.files.push_back({"{sys}\\" + std::to_string(i) + ".txt", "x", {}, {}});
    many.files.push_back({"{sys}\\0.txt", "x", {}, {}});
    CHECK(run(tmp, many) == refused("asks for a password, runs code of its own as it installs and puts files "
                                    "outside the game's folder ({sys}\\0.txt, {sys}\\1.txt, {sys}\\2.txt and 2 "
                                    "more)"));
    Spec nothing;
    nothing.files = {{"{tmp}\\a.txt", "a", {}, {}}};
    CHECK(run(tmp, nothing) == "Mod.exe is an installer that puts no files in the game's folder");
}

void testDamaged(const std::filesystem::path &tmp) {
    const auto refusal = [&](const std::vector<uint8_t> &bytes) {
        Files ignored;
        return unpack(put(tmp / "Mod.exe", bytes), ignored);
    };
    const std::string damaged = "Mod.exe is a damaged Inno Setup installer";
    for (const Version v : {k5500, k6500, k6700}) {
        const Spec s = basic(v);
        const Built b = build(s);
        CHECK(refusal(b.bytes).empty());
        // Any byte of the setup data changed is caught by a CRC; any cut, by a size.
        bool all = true;
        for (size_t at = b.setupAt; at < b.bytes.size(); at += 7) {
            auto changed = b.bytes;
            changed[at] ^= 0x10;
            all = all && !refusal(changed).empty();
        }
        CHECK(all);
        for (const size_t at : {b.bytes.size() - 1, b.locationsAt + 3, b.entriesAt + 20, b.setupAt + 63}) {
            auto cut = b.bytes;
            cut.resize(at);
            CHECK(refusal(cut) == damaged);
        }
        // A chunk's bytes: its ID, what it holds.
        auto id = b.bytes;
        id[b.chunksAt] ^= 1;
        CHECK(refusal(id) == damaged);
        // Past LZMA2's property byte and its chunk's header, in the file's bytes.
        auto data = b.bytes;
        data[b.chunksAt + 4 + 6] ^= 1;
        CHECK(!refusal(data).empty());
    }
    // The setup data's start past the file's end.
    auto past = build(basic(k6401)).bytes;
    set32(past, kTableAt + 32, static_cast<uint32_t>(past.size() - 63));
    set32(past, kTableAt + 40, crc32(&past[kTableAt], 40));
    CHECK(refusal(past) == damaged);
    set32(past, kTableAt + 32, 0x7fffffff);
    set32(past, kTableAt + 40, crc32(&past[kTableAt], 40));
    CHECK(refusal(past) == damaged);

    // A file's bytes not as its hash says: stored, so the change gets through.
    Spec stored = basic(k6000);
    stored.method = 0;
    Built b = build(stored);
    b.bytes[b.chunksAt + 4] ^= 1;
    CHECK(refusal(b.bytes) == "Mod.exe: Data/Cars/car.viv doesn't match its hash");
    stored.version = k7101;
    b = build(stored);
    b.bytes[b.chunksAt + 4] ^= 1;
    CHECK(refusal(b.bytes) == "Mod.exe: Data/Cars/car.viv doesn't match its hash");

    // Versions it doesn't read.
    const auto withId = [&](std::string id, Version v = k6401) {
        Spec s = basic(v);
        s.compressBlocks = false;
        auto bytes = build(s).bytes;
        const size_t at = build(s).setupAt;
        id.resize(64);
        std::copy(id.begin(), id.end(), bytes.begin() + static_cast<ptrdiff_t>(at));
        return refusal(bytes);
    };
    const std::string unknown = "Mod.exe is an Inno Setup installer of a version Reluva doesn't read (";
    CHECK(withId("Inno Setup Setup Data (6.4.0.1)").empty());
    CHECK(withId("Inno Setup Setup Data (5.1.0)") == unknown + "Inno Setup Setup Data (5.1.0))");
    CHECK(withId("Inno Setup Setup Data (7.2.0)") == unknown + "Inno Setup Setup Data (7.2.0))");
    CHECK(withId("Inno Setup Setup Data (6.4.0.1) (x)") == unknown + "Inno Setup Setup Data (6.4.0.1) (x))");
    CHECK(withId("Inno Setup Setup Data (6.4.0.1") == unknown + "Inno Setup Setup Data (6.4.0.1)");
    CHECK(withId("Inno Setup Data (6.4.0.1)") == unknown + "Inno Setup Data (6.4.0.1))");
    CHECK(withId("Inno Setup Setup Data (6.1.0)", k6100) == unknown + "Inno Setup Setup Data (6.1.0))");
    CHECK(withId("Inno Setup Setup Data (6.0.0) (u)", k6000).empty());
    CHECK(withId("Inno Setup Setup Data (6.3.0) (u)", k6300).empty());
    CHECK(withId(std::string("Inno Setup Setup Data (\xe9)")) == unknown + "Inno Setup Setup Data (é))");

    // Fields that don't hold together: changed in its stored blocks, where nothing else checks them.
    const auto entries = [&](Spec s, size_t at, uint32_t value, bool locations = false) {
        s.compressBlocks = false;
        Built bb = build(s);
        const size_t block = locations ? bb.locationsAt : bb.entriesAt;
        const size_t header = s.version >= k6700 ? 13 : 9;
        const size_t piece = std::min<size_t>(4096, (bb.bytes[block + 4] | bb.bytes[block + 5] << 8) - 4);
        set32(bb.bytes, block + header + 4 + at, value);
        set32(bb.bytes, block + header, crc32(&bb.bytes[block + header + 4], piece));
        return refusal(bb.bytes);
    };
    Spec oneFile = basic(k6401);
    oneFile.files.resize(1);
    const size_t fixedAt = (32 + 4) * 4;                             // past the header's empty Strings and AnsiStrings
    CHECK(entries(oneFile, fixedAt + 7 * 4, 0xffffffff) == damaged); // a count below 0
    CHECK(entries(oneFile, fixedAt + 7 * 4, 0x10000000) == damaged); // more files than fit
    CHECK(entries(oneFile, fixedAt + 8 * 4, 2) == damaged);          // locations not the block's size
    CHECK(entries(oneFile, fixedAt + 160, 5) == damaged);            // a compressor it doesn't have
    CHECK(entries(oneFile, 0, 0x7fffffff) == damaged);               // a String past the block's end
    CHECK(entries(oneFile, 0, 7, true).empty());                     // the location's first slice
    CHECK(entries(oneFile, 8, 0x100000, true) == damaged);           // a chunk past the file's end
    CHECK(entries(oneFile, 28, 0xfffff, true) == damaged);           // a chunk past the file's end
    CHECK(entries(oneFile, 20, 1000, true) == damaged);              // a file past its chunk's end
    // A file's location past those there are.
    Spec loc = basic(k6401);
    loc.files.resize(1);
    loc.files.push_back({"{app}\\b.txt", "b", {}, {}});
    loc.files.back().stored = 2;
    CHECK(run(tmp, loc) == damaged);
    loc.files.back().stored = 1;
    CHECK(run(tmp, loc).empty());
    // A compressor it doesn't have, where no chunk is compressed.
    Spec storedOneFile = oneFile;
    storedOneFile.method = 0;
    CHECK(entries(storedOneFile, fixedAt + 160, 5) == damaged);
    // A chunk said to be compressed where nothing is: its bytes, zlib's
    // of a thousand a's, are left as they are.
    storedOneFile.files[0].bytes =
        std::string("\x78\xda\x4b\x4c\x1c\x05\xa3\x60\x14\x0c\x77\x00\x00\xf9\xd8\x7a\xf8", 17);
    CHECK(entries(storedOneFile, 81, 0x80000000, true) == damaged);
    // A chunk's start past 4 GiB, from 6.5.2.
    Spec wide = basic(k6502);
    wide.files.resize(1);
    CHECK(entries(wide, 12, 1, true) == damaged);
    // A block's last piece too short for its CRC.
    oneFile.compressBlocks = false;
    Built shortPiece = build(oneFile);
    const size_t at = shortPiece.locationsAt;
    shortPiece.bytes[at + 4] += 3; // one location, 91 bytes stored: the low byte holds the size
    set32(shortPiece.bytes, at, crc32(&shortPiece.bytes[at + 4], 5));
    shortPiece.bytes.insert(shortPiece.bytes.end(), 3, 0);
    CHECK(refusal(shortPiece.bytes) == damaged);
    // zlib's header: deflate, a window up to 32 KiB, its check, no dictionary.
    Spec zlib = oneFile;
    zlib.method = 1;
    const Built z = build(zlib);
    const auto header = [&](uint8_t cmf, uint8_t flags, bool fix = true) {
        auto bytes = z.bytes;
        if (fix)
            flags = static_cast<uint8_t>((flags & 0xe0) | (31 - (cmf << 8 | (flags & 0xe0)) % 31) % 31);
        bytes[z.chunksAt + 4] = cmf;
        bytes[z.chunksAt + 5] = flags;
        return refusal(bytes);
    };
    CHECK(header(0x78, 0x01, false).empty());
    CHECK(header(0x78, 0xc0).empty());
    CHECK(header(0x79, 0) == damaged);
    CHECK(header(0x88, 0) == damaged);
    CHECK(header(0x78, 0x02, false) == damaged);
    CHECK(header(0x78, 0x20) == damaged);
}

void testLimits(const std::filesystem::path &tmp) {
    Spec s;
    s.method = 0;
    s.files = {{"{app}\\a.txt", "12345", {}, {}}, {"{app}\\b.txt", "1234", {}, {}}};
    Files got;
    CHECK(run(tmp, s, got, 2, 5, 9).empty());
    CHECK((got == Files{{"a.txt", "12345"}, {"b.txt", "1234"}}));
    CHECK(run(tmp, s, got, 1) == "Mod.exe has more than 1 files");
    CHECK(run(tmp, s, got, 2, 4) == "Mod.exe: a.txt is too large to unpack");
    CHECK(run(tmp, s, got, 2, 5, 8) == "Mod.exe is too large to unpack");
    // Solid, a chunk is unpacked whole: what it holds is the limit.
    s.solid = true;
    s.method = 3;
    CHECK(run(tmp, s, got, 2, 9, 9).empty());
    CHECK(run(tmp, s, got, 2, 8, 9) == "Mod.exe: b.txt is too large to unpack");
    s.files[1].when.languages = "fr";
    CHECK(run(tmp, s, got, 2, 5, 5).empty());
    s.files[1].when.languages = "";
    s.files[0].when.languages = "fr";
    CHECK(run(tmp, s, got, 2, 5, 5) == "Mod.exe: b.txt is too large to unpack");
    CHECK(run(tmp, s, got, 2, 4, 9) == "Mod.exe: b.txt is too large to unpack");
    s.method = 1;
    CHECK(run(tmp, s, got, 2, 8, 9) == "Mod.exe: b.txt is too large to unpack");
    s.files[0].when.languages = "";
    s.method = 4;
    CHECK(run(tmp, s, got, 2, 9, 9).empty());
    // A chunk is unpacked as far as the furthest file in it, whatever their order.
    Spec order;
    order.solid = true;
    order.method = 3;
    order.files = {
        {"{app}\\a.txt", "aaaa", {}, {}}, {"{app}\\b.txt", "bbbbbbbb", {}, {}}, {"{app}\\c.txt", "", {}, {}, 0}};
    CHECK(run(tmp, order, got).empty());
    CHECK((got == Files{{"a.txt", "aaaa"}, {"b.txt", "bbbbbbbb"}, {"c.txt", "aaaa"}}));
    // zlib's chunks, with what deflate can't be larger than.
    Spec z;
    z.method = 1;
    z.solid = true;
    z.files = {{"{app}\\a.txt", "12345", {}, {}}, {"{app}\\b.txt", "1234", {"", "", "fr"}, {}}};
    CHECK(run(tmp, z, got, 2, 5, 9) == "Can't unpack a file from Mod.exe: Damaged deflate data");
}

void testChanged(const std::filesystem::path &tmp) {
    Spec s = basic(k6502);
    s.method = 0;
    const auto path = put(tmp / "Mod.exe", build(s).bytes);
    InnoInstaller inno;
    CHECK(succeeded(inno.open(path, kTableAt, 100, 1 << 20, 1 << 20)));
    s.files[0].bytes = "viv-date";
    put(path, build(s).bytes);
    CHECK(inno.read([](size_t, std::vector<uint8_t> &) { return Error::success(); }).message ==
          "Mod.exe: Data/Cars/car.viv doesn't match its hash");
    s.files[0].bytes = "viv-data!";
    put(path, build(s).bytes);
    CHECK(inno.read([](size_t, std::vector<uint8_t> &) { return Error::success(); }).message ==
          "Mod.exe has changed since it was checked");
    std::filesystem::remove(path);
    CHECK(inno.read([](size_t, std::vector<uint8_t> &) { return Error::success(); }).message == "Can't read Mod.exe");
    // What `each` says is what read() says.
    put(path, build(basic(k6502)).bytes);
    CHECK(succeeded(inno.open(path, kTableAt, 100, 1 << 20, 1 << 20)));
    size_t calls = 0;
    CHECK(inno.read([&](size_t, std::vector<uint8_t> &) {
                  ++calls;
                  return Error::fail("stop");
              })
              .message == "stop");
    CHECK(calls == 1);
    // A failed open keeps no files.
    Spec password = basic(k6502);
    password.password = true;
    put(path, build(password).bytes);
    CHECK(static_cast<bool>(inno.open(path, kTableAt, 100, 1 << 20, 1 << 20)));
    CHECK(inno.files().empty());
    Spec stored = basic(k6502);
    stored.method = 0;
    Built b = build(stored);
    b.bytes[b.chunksAt + 4] ^= 1;
    put(path, b.bytes);
    CHECK(static_cast<bool>(inno.open(path, kTableAt, 100, 1 << 20, 1 << 20)));
    CHECK(inno.files().empty());
}

std::string readText(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

void testPackage(const std::filesystem::path &tmp) {
    ContentPackageInfo info;
    CHECK(succeeded(inspectContentPackage(put(tmp / "Mod.exe", build(basic(k6600)).bytes), {}, info)));
    CHECK((info.names == std::vector<std::string>{"Data/Cars/car.viv", "tool.dll", "Readme.txt"}));
    std::filesystem::path folder;
    CHECK(succeeded(importContentPackage(tmp / "store", tmp / "Mod.exe", {}, folder)));
    CHECK(readText(folder / "Data" / "Cars" / "car.viv") == "viv-data");
    CHECK(readText(folder / "Readme.txt") == "read me");
    Spec code = basic(k6600);
    code.code = true;
    CHECK(inspectContentPackage(put(tmp / "Setup.exe", build(code).bytes), {}, info).message ==
          "Setup.exe is an installer that runs code of its own as it installs, which Reluva can't do for it");
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.inno", {
                                                                {"versions", testVersions},
                                                                {"found", testFound},
                                                                {"choices", testChoices},
                                                                {"places", testPlaces},
                                                                {"refused", testRefused},
                                                                {"damaged", testDamaged},
                                                                {"limits", testLimits},
                                                                {"changed", testChanged},
                                                                {"package", testPackage},
                                                            });
