// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo's unit tests: MMFW resource files' header, tables and
// checksum, and the sounds' table, on files built here.
//
//   reluva-tests scoobydoo.unit.mmfw

#include "common/stream.h"
#include "engines/scoobydoo/formats/mmfw.h"
#include "engines/scoobydoo/formats/sounds.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::scoobydoo;

namespace {

namespace stdfs = std::filesystem;

// Writes numbers in one byte order.
struct Writer {
    bool big = true;
    std::vector<uint8_t> out;

    void u16(uint16_t v) {
        out.push_back(uint8_t(big ? v >> 8 : v));
        out.push_back(uint8_t(big ? v : v >> 8));
    }
    void u32(uint32_t v) {
        u16(uint16_t(big ? v >> 16 : v));
        u16(uint16_t(big ? v : v >> 16));
    }
    void bytes(const std::string &s, size_t size) {
        for (size_t i = 0; i < size; i++)
            out.push_back(i < s.size() ? uint8_t(s[i]) : 0);
    }
};

struct Entry {
    std::string name;
    std::vector<uint8_t> data;
    uint32_t time = 0;
};

// A file of `kind` with `entries`, laid out as the game's are, and its
// checksum right unless `breakChecksum`. The kind's own table is
// `kindTable`, or only its version, 12.
std::vector<uint8_t> makeFile(const std::string &tag, bool big, bool named, const std::vector<Entry> &entries,
                              bool breakChecksum = false, const std::vector<uint8_t> &kindTable = {0, 12}) {
    Writer w;
    w.big = big;
    w.bytes(tag, 16);
    w.bytes(big ? "MM" : "II", 2);
    w.u16(3);
    w.u32(0); // the checksum, below
    w.u16(10000);
    w.u32(0x2e0f2ac1);
    w.u32(0x2e0f2ac2);
    w.u16(uint16_t(entries.size()));
    const size_t tables = (entries.size() + 1) * 4 + (named ? 2 + entries.size() * 36 : 0) + kindTable.size();
    uint32_t at = uint32_t(0x24 + tables);
    for (const Entry &e : entries) {
        w.u32(at);
        at += uint32_t(e.data.size());
    }
    w.u32(at);
    if (named) {
        w.u16(0);
        for (const Entry &e : entries)
            w.bytes(e.name, 32);
        for (const Entry &e : entries)
            w.u32(e.time);
    }
    w.out.insert(w.out.end(), kindTable.begin(), kindTable.end());
    for (const Entry &e : entries)
        w.out.insert(w.out.end(), e.data.begin(), e.data.end());
    const uint32_t crc = mmfwCrc(0, w.out.data() + 0x18, w.out.size() - 0x18) ^ (breakChecksum ? 1 : 0);
    for (int i = 0; i < 4; i++)
        w.out[0x14 + i] = uint8_t(big ? crc >> (24 - 8 * i) : crc >> (8 * i));
    return w.out;
}

// The checksum's table is the program's, not CRC-32/MPEG-2's, whose
// check value for these bytes is 0376e6e7.
void testCrc() {
    const std::string digits = "123456789";
    CHECK(mmfwCrc(0, reinterpret_cast<const uint8_t *>(digits.data()), digits.size()) == 0x96fc4b4b);
    CHECK(mmfwCrc(0, nullptr, 0) == 0);
}

void testPictures(const stdfs::path &tmp) {
    const std::vector<Entry> entries = {{"AhmedSzALips_01", {1, 2, 3}, 0xb77d95d6}, {"Toolbar.PICT", {4, 5}, 0}};
    CHECK(writeFile(tmp / "HD.MMP", makeFile("MMFW Pictures", true, true, entries)));
    ResourceFile file;
    CHECK(!file.open(tmp / "HD.MMP"));
    CHECK(file.kind() == ResourceKind::kPictures);
    CHECK(file.bigEndian());
    CHECK(file.version() == 3);
    CHECK(file.field18() == 10000 && file.field1a() == 0x2e0f2ac1 && file.field1e() == 0x2e0f2ac2);
    CHECK(file.entries().size() == 2);
    CHECK(file.entries()[0].name == "AhmedSzALips_01");
    CHECK(file.entries()[0].modified == 0xb77d95d6);
    CHECK(macToUnixTime(file.entries()[0].modified) == 995616086); // 2001-07-20 08:01:26
    CHECK(file.entries()[1].size == 2);
    CHECK(file.find("toolbar.pict") == 1 && file.find("none") == -1);
    std::vector<uint8_t> data;
    CHECK(!file.read(1, data) && data == std::vector<uint8_t>({4, 5}));
    CHECK(!file.readTables(data) && data == std::vector<uint8_t>({0, 12}));
    uint32_t crc = 0;
    CHECK(!file.checksum(crc) && crc == file.storedChecksum());
}

// Scripts are little-endian, and have no names or times in this table.
void testScripts(const stdfs::path &tmp) {
    CHECK(writeFile(tmp / "Mummy.mms", makeFile("MMFW Scripts", false, false, {{"", {9, 8, 7}, 0}})));
    ResourceFile file;
    CHECK(!file.open(tmp / "Mummy.mms"));
    CHECK(file.kind() == ResourceKind::kScripts && !file.bigEndian());
    CHECK(file.entries().size() == 1 && file.entries()[0].name.empty() && file.entries()[0].size == 3);
    CHECK(file.tableOffset() == 0x24 + 8);
    uint32_t crc = 0;
    CHECK(!file.checksum(crc) && crc == file.storedChecksum());
}

// Two sounds, two seconds and a fifth of one: a field at a time.
void testSounds(const stdfs::path &tmp) {
    const std::vector<uint8_t> table = {0, 8, 69, 13, 34,   9, 0, 0, 0,    50, 0, 0,
                                        0, 5, 0,  1,  0x58, 0, 0, 0, 0x22, 0,  0, 0};
    CHECK(writeFile(tmp / "HD.MMA",
                    makeFile("MMFW Sounds", true, true, {{"a.AIF", {1}, 0}, {"b.AIF", {2}, 0}}, false, table)));
    SoundFile file;
    CHECK(!file.open(tmp / "HD.MMA") && file.sounds().size() == 2 && file.fileNumber() == 10000);
    if (file.sounds().size() == 2) {
        CHECK(file.sounds()[0].kind == 69 && file.sounds()[0].kind2 == 34);
        CHECK(file.sounds()[0].length == 50 && file.sounds()[0].milliseconds() == 2000);
        CHECK(file.sounds()[0].unpackedSize == 88064);
        CHECK(file.sounds()[1].milliseconds() == 200 && file.sounds()[1].unpackedSize == 8704);
    }
    // Another version, and a table cut short.
    CHECK(writeFile(tmp / "old.MMA", makeFile("MMFW Sounds", true, true, {{"a", {1}, 0}}, false, {0, 7})));
    CHECK(file.open(tmp / "old.MMA"));
    CHECK(writeFile(tmp / "short.MMA", makeFile("MMFW Sounds", true, true, {{"a", {1}, 0}}, false, {0, 8, 69})));
    CHECK(file.open(tmp / "short.MMA"));
    CHECK(writeFile(tmp / "HD.MMP", makeFile("MMFW Pictures", true, true, {{"a", {1}, 0}})));
    CHECK(file.open(tmp / "HD.MMP"));
}

void testBroken(const stdfs::path &tmp) {
    ResourceFile file;
    std::vector<uint8_t> bytes = makeFile("MMFW Sounds", true, true, {{"a", {1}, 0}}, true);
    CHECK(writeFile(tmp / "bad.MMA", bytes));
    CHECK(!file.open(tmp / "bad.MMA"));
    uint32_t crc = 0;
    CHECK(!file.checksum(crc) && crc != file.storedChecksum());

    bytes.push_back(0); // the last offset no longer the size
    CHECK(writeFile(tmp / "long.MMA", bytes));
    CHECK(file.open(tmp / "long.MMA"));

    bytes = makeFile("MMFW Sounds", true, true, {}, false);
    bytes[0x13] = 2;
    CHECK(writeFile(tmp / "v2.MMA", bytes));
    CHECK(file.open(tmp / "v2.MMA"));

    CHECK(writeFile(tmp / "other.bin", std::vector<uint8_t>(64, 'x')));
    CHECK(file.open(tmp / "other.bin"));
}

} // namespace

static const reluva::test::Suite kSuite("scoobydoo.unit.mmfw",
                                        {
                                            {"checksum", [](const stdfs::path &) { testCrc(); }},
                                            {"pictures", [](const stdfs::path &tmp) { testPictures(tmp); }},
                                            {"sounds", [](const stdfs::path &tmp) { testSounds(tmp); }},
                                            {"scripts", [](const stdfs::path &tmp) { testScripts(tmp); }},
                                            {"broken", [](const stdfs::path &tmp) { testBroken(tmp); }},
                                        });
