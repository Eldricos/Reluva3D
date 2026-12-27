// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Compound files (common/compound_file.h), built by the test.

#include "common/bytes.h"
#include "common/compound_file.h"

#include "tests/support/compound_file_writer.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <tuple>
#include <vector>

using namespace reluva;

namespace {

std::vector<uint8_t> bytes(size_t n, uint8_t seed) {
    std::vector<uint8_t> out(n);
    for (size_t i = 0; i < n; ++i)
        out[i] = uint8_t(seed + i * 7 + i / 251);
    return out;
}

// A small stream and a large one at the root, and a storage with one of each.
std::vector<test::CompoundEntry> sample() {
    return {{u"small", bytes(100, 1), false, u""},
            {u"Folder", {}, true, u""},
            {u"inner", bytes(64, 2), false, u"Folder"},
            {u"empty", {}, false, u""},
            {u"inner big", bytes(5000, 3), false, u"Folder"},
            {u"large", bytes(9000, 4), false, u""}};
}

void checkSample(const CompoundFile &cf) {
    CHECK(cf.entries().size() == 7 && cf.entries()[0].type == CompoundFileEntry::Type::kRoot);
    const int folder = cf.find(u"Folder");
    CHECK(folder > 0 && cf.entries()[size_t(folder)].type == CompoundFileEntry::Type::kStorage);
    CHECK(cf.find(u"inner") < 0 && cf.find(u"FOLDER") < 0);
    std::vector<uint8_t> out;
    for (const auto &[name, parent, size, seed] :
         {std::tuple{u"small", 0, 100, 1}, std::tuple{u"inner", folder, 64, 2}, std::tuple{u"empty", 0, 0, 0},
          std::tuple{u"inner big", folder, 5000, 3}, std::tuple{u"large", 0, 9000, 4}}) {
        const int at = cf.find(name, parent);
        CHECK(at > 0 && cf.entries()[size_t(at)].parent == parent);
        if (at <= 0)
            continue;
        CHECK(!cf.read(cf.entries()[size_t(at)], out) && out == bytes(size_t(size), uint8_t(seed)));
        // Each storage comes before what it holds.
        CHECK(cf.entries()[size_t(at)].parent < at);
    }
    CHECK(cf.read(cf.entries()[size_t(folder)], out));
}

void testVersions() {
    for (const int version : {3, 4}) {
        CompoundFile cf;
        CHECK(!cf.open(test::makeCompoundFile(sample(), {version})));
        checkSample(cf);
    }
    // The last sector cut where the data ends; a size's high half set in version 3.
    CompoundFile cf;
    CHECK(!cf.open(test::makeCompoundFile(sample(), {3, 0, true, true})));
    checkSample(cf);
    // FAT sectors past the header's 109, listed in two DIFAT sectors.
    std::vector<uint8_t> file = test::makeCompoundFile(sample(), {3, 300});
    CHECK(readLE32(file.data() + 72) == 2 && !cf.open(file));
    checkSample(cf);
    // A stream reaching sectors only those FAT sectors map: 7 MB.
    std::vector<test::CompoundEntry> entries = sample();
    entries.push_back({u"huge", bytes(7200000, 5), false, u""});
    file = test::makeCompoundFile(entries);
    std::vector<uint8_t> out;
    CHECK(readLE32(file.data() + 72) == 1 && !cf.open(file) && cf.find(u"huge") > 0 &&
          !cf.read(cf.entries()[size_t(cf.find(u"huge"))], out) && out == entries.back().data);
}

void testRefused() {
    const std::vector<uint8_t> good = test::makeCompoundFile(sample());
    CompoundFile cf;
    CHECK(cf.open({}) && cf.open(std::vector<uint8_t>(600, 0)));
    std::vector<uint8_t> bad = good;
    bad[26] = 5; // a version not known
    CHECK(cf.open(bad));
    bad = good;
    bad[30] = 12; // version 3's sectors are 512 bytes
    CHECK(cf.open(bad));
    // The directory's first sector pointing at itself: a loop.
    bad = good;
    const uint32_t dir = readLE32(good.data() + 48);
    const size_t fat = (size_t(readLE32(good.data() + 76)) + 1) * 512;
    writeLE32(bad.data() + fat + dir * 4, dir);
    CHECK(cf.open(bad));
    // A sibling naming the root again.
    bad = good;
    const size_t entry1 = (size_t(dir) + 1) * 512 + 128;
    for (size_t e = 1; e < 7; ++e)
        if (readLE32(bad.data() + entry1 + (e - 1) * 128 + 72) == 0xffffffff) {
            writeLE32(bad.data() + entry1 + (e - 1) * 128 + 72, 0);
            break;
        }
    CHECK(cf.open(bad));
    // A stream's size beyond its chain, and the file cut through a stream.
    bad = good;
    for (size_t e = 0; e < 6; ++e)
        if (readLE32(bad.data() + entry1 + e * 128 + 120) == 9000)
            writeLE32(bad.data() + entry1 + e * 128 + 120, 9000 + 512);
    CHECK(!cf.open(bad));
    std::vector<uint8_t> out;
    CHECK(cf.read(cf.entries()[size_t(cf.find(u"large"))], out));
    bad = good;
    bad.resize(bad.size() - 1000);
    CHECK(!cf.open(bad) && cf.read(cf.entries()[size_t(cf.find(u"large"))], out));
    test::eachDamaged(good, 200, [](const std::vector<uint8_t> &copy) {
        CompoundFile damaged;
        if (damaged.open(copy))
            return;
        std::vector<uint8_t> read;
        for (const CompoundFileEntry &e : damaged.entries())
            if (e.type == CompoundFileEntry::Type::kStream)
                static_cast<void>(damaged.read(e, read));
    });
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.compound_file",
           {
               {"versions 3 and 4", [](const std::filesystem::path &) { testVersions(); }},
               {"damaged files refused", [](const std::filesystem::path &) { testRefused(); }},
           });
