// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo's unit tests: MMFW resource files' header, tables and
// checksum, the sounds' table and entries, and Verify Game Files, on
// files built here.
//
//   reluva-tests scoobydoo.unit.mmfw

#include "common/stream.h"
#include "engines/scoobydoo/formats/mmfw.h"
#include "engines/scoobydoo/formats/sounds.h"

#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <fstream>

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

// Two sounds: a line of two seconds, with lips, and a sound of two
// channels without: a field at a time.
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
        // Without lips, its samples' time: 8704 bytes of two channels.
        CHECK(file.sounds()[1].milliseconds() == 98 && file.sounds()[1].unpackedSize == 8704);
        CHECK(file.sounds()[0].codec() == SoundCodec::kEpac && file.sounds()[1].codec() == SoundCodec::kBytes);
        CHECK(file.sounds()[0].channels() == 1 && file.sounds()[1].channels() == 2);
    }
    // Another version, and a table cut short.
    CHECK(writeFile(tmp / "old.MMA", makeFile("MMFW Sounds", true, true, {{"a", {1}, 0}}, false, {0, 7})));
    CHECK(file.open(tmp / "old.MMA"));
    CHECK(writeFile(tmp / "short.MMA", makeFile("MMFW Sounds", true, true, {{"a", {1}, 0}}, false, {0, 8, 69})));
    CHECK(file.open(tmp / "short.MMA"));
    CHECK(writeFile(tmp / "HD.MMP", makeFile("MMFW Pictures", true, true, {{"a", {1}, 0}})));
    CHECK(file.open(tmp / "HD.MMP"));
}

// A table as the game's is laid out: levels 0 to 47 (here 100 times the
// code), then steps of a mantissa shifted down a place each 8 codes.
SoundBytesTable soundBytesTable() {
    SoundBytesTable t{};
    for (int c = 0; c < 128; ++c) {
        int v = c * 100;
        if (c >= 48) {
            const int group = (c - 48) / 8;
            const int m = (c - 48) % 8;
            v = group == 9 ? m : (8 + m) << (8 - group);
        }
        t[size_t(c)] = int16_t(v);
        t[size_t(c + 128)] = int16_t(-v);
    }
    return t;
}

void testSoundBytes(const stdfs::path &tmp) {
    const SoundBytesTable t = soundBytesTable();
    // A level, two steps up (2048, then 8), one down (-7), 248 for 0
    // itself, and a step from there.
    const std::vector<int16_t> mono = decodeSoundBytes(t, {10, 48, 112, 255, 248, 112}, 1);
    CHECK(mono == std::vector<int16_t>({1000, 3048, 3056, 3049, 0, 8}));
    // Each channel steps from its own last sample.
    const std::vector<int16_t> stereo = decodeSoundBytes(t, {1, 2, 112, 113}, 2);
    CHECK(stereo == std::vector<int16_t>({100, 200, 108, 209}));
    // A film's track goes on from its last run's sample.
    SoundBytesLast last{};
    CHECK(decodeSoundBytes(t, {10}, 1, last) == std::vector<int16_t>({1000}) && last[0] == 1000);
    CHECK(decodeSoundBytes(t, {112}, 1, last) == std::vector<int16_t>({1008}) && last[0] == 1008);
    SoundBytesTable read;
    CHECK(readSoundBytesTable(tmp / "none.exe", read));

    // A SoundBytes entry with lips: 2 shapes, then 4 samples.
    const std::vector<uint8_t> table = {0, 8, 0x45, 9, 0, 0, 0, 2, 0, 0, 0, 8};
    CHECK(writeFile(tmp / "bytes.MMA",
                    makeFile("MMFW Sounds", true, true, {{"a.aif", {7, 9, 1, 48, 112, 255}, 0}}, false, table)));
    SoundFile file;
    CHECK(!file.open(tmp / "bytes.MMA"));
    SoundEntry entry;
    CHECK(!file.readEntry(0, entry) && entry.lips == std::vector<uint8_t>({7, 9}) && entry.data.size() == 4);
    audio::Sound sound;
    SoundTables tables;
    tables.bytes = t;
    CHECK(!file.decode(0, tables, sound) && sound.rate == 22050 && sound.channels == 1);
    CHECK(sound.samples == std::vector<int16_t>({100, 2148, 2156, 2149}));
    CHECK(file.sounds()[0].milliseconds() == 80);
}

// An EPAC entry: lips, its blocks' sizes, then the blocks.
void testEpacEntry(const stdfs::path &tmp) {
    const std::vector<uint8_t> table = {0, 8, 0x45, 0x22, 0, 0, 0, 1, 0, 0, 0x10, 0};
    const std::vector<uint8_t> data = {5, 0, 2, 0, 1, 2, 3, 4};
    CHECK(writeFile(tmp / "epac.MMA", makeFile("MMFW Sounds", true, true, {{"a.aif", data, 0}}, false, table)));
    SoundFile file;
    CHECK(!file.open(tmp / "epac.MMA"));
    SoundEntry entry;
    CHECK(!file.readEntry(0, entry));
    CHECK(entry.lips == std::vector<uint8_t>({5}) && entry.blocks == std::vector<uint16_t>({2, 1}));
    CHECK(entry.data == std::vector<uint8_t>({2, 3, 4}));
    audio::Sound sound;
    CHECK(file.decode(0, SoundTables{}, sound)); // no EPAC tables read
    // Blocks that don't come to the entry's size.
    const std::vector<uint8_t> shortData = {5, 0, 2, 0, 9, 2, 3, 4};
    CHECK(writeFile(tmp / "bad.MMA", makeFile("MMFW Sounds", true, true, {{"a.aif", shortData, 0}}, false, table)));
    CHECK(!file.open(tmp / "bad.MMA") && file.readEntry(0, entry));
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

// A game folder as an import leaves it, of an unknown release, as these
// files' sizes aren't the GSP CD's: every file asked for, and the resource
// files' tables read.
void testVerify(const stdfs::path &tmp) {
    const struct {
        const char *name;
        const char *tag;
    } files[] = {{"Mummy.mms", "MMFW Scripts"},  {"HD.MMP", "MMFW Pictures"},       {"HD.MMA", "MMFW Sounds"},
                 {"Mummy_HD.MMF", "MMFW Films"}, {"cd/Mummy.MMP", "MMFW Pictures"}, {"cd/Mummy.MMA", "MMFW Sounds"},
                 {"cd/Mummy.MMF", "MMFW Films"}, {"cd/Mummy_01.MMF", "MMFW Films"}, {"cd/Mummy_02.MMF", "MMFW Films"}};
    stdfs::create_directories(tmp / "cd");
    for (const auto &file : files)
        CHECK(writeFile(tmp / file.name,
                        makeFile(file.tag, std::string(file.tag) != "MMFW Scripts", true, {{"one", {1, 2, 3}, 0}})));
    for (const char *name : {"Scooby.exe", "cd/TLClogo.AVI", "cd/IBSlogo.avi", "cd/WBlogo.AVI"})
        std::ofstream(tmp / name) << "not the game's";
    test::checkVerifyGameFiles("scoobydoo", "jinx", tmp, "cd/Mummy_02.MMF", "HD.MMA", "HD.MMP");
}

} // namespace

static const reluva::test::Suite kSuite("scoobydoo.unit.mmfw",
                                        {
                                            {"checksum", [](const stdfs::path &) { testCrc(); }},
                                            {"pictures", [](const stdfs::path &tmp) { testPictures(tmp); }},
                                            {"sounds", [](const stdfs::path &tmp) { testSounds(tmp); }},
                                            {"sound bytes", [](const stdfs::path &tmp) { testSoundBytes(tmp); }},
                                            {"epac entry", [](const stdfs::path &tmp) { testEpacEntry(tmp); }},
                                            {"scripts", [](const stdfs::path &tmp) { testScripts(tmp); }},
                                            {"broken", [](const stdfs::path &tmp) { testBroken(tmp); }},
                                            {"verify", [](const stdfs::path &tmp) { testVerify(tmp); }},
                                        });
