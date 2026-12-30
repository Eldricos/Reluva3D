// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Battleship: Surface Thunder's unit tests: MGF archives, made up in the
// tests as docs/engines/surfacethunder/formats/mgf.md lays them out.

#include "engines/surfacethunder/formats/mgf.h"

#include "common/bytes.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::surfacethunder;

namespace {

struct File {
    std::string name;
    std::string data;
};

// The entries in the order given, their names and data in the opposite
// order (as the game's archives often have them), with `padding` zero
// bytes after the entries and after the names.
std::vector<uint8_t> makeArchive(const std::vector<File> &files, size_t padding = 0) {
    const size_t entries = 0x18;
    std::vector<uint8_t> a(entries + 16 * files.size() + padding, 0);
    std::vector<uint32_t> nameAt(files.size());
    for (size_t i = files.size(); i-- > 0;) {
        nameAt[i] = uint32_t(a.size());
        a.insert(a.end(), files[i].name.begin(), files[i].name.end());
        a.push_back(0);
    }
    a.resize(a.size() + padding, 0);
    const uint32_t tableEnd = uint32_t(a.size());
    std::vector<uint32_t> dataAt(files.size());
    for (size_t i = files.size(); i-- > 0;) {
        dataAt[i] = uint32_t(a.size());
        a.insert(a.end(), files[i].data.begin(), files[i].data.end());
    }
    writeLE32(a.data(), 0x7346474d);
    writeLE16(a.data() + 4, 1);
    writeLE16(a.data() + 6, 1);
    writeLE32(a.data() + 8, uint32_t(a.size()));
    writeLE32(a.data() + 12, uint32_t(files.size()));
    writeLE32(a.data() + 16, tableEnd);
    writeLE32(a.data() + 20, uint32_t(entries));
    for (size_t i = 0; i < files.size(); ++i) {
        uint8_t *e = a.data() + entries + 16 * i;
        writeLE32(e, nameAt[i]);
        writeLE32(e + 4, uint32_t(files[i].data.size()));
        writeLE32(e + 8, 967765148);
        writeLE32(e + 12, dataAt[i]);
    }
    return a;
}

std::string text(const std::vector<uint8_t> &v) {
    return {v.begin(), v.end()};
}

void testRead(const std::filesystem::path &tmp) {
    const std::vector<File> files = {{"BS_Text.mgText", "some text"}, {"Data.mak", ""}, {"msn00.mgText", "a"}};
    for (size_t padding : {0, 16}) {
        const std::vector<uint8_t> bytes = makeArchive(files, padding);
        const std::filesystem::path path = tmp / ("a" + std::to_string(padding) + ".mgf");
        test::writeFile(path, bytes);
        MgfArchive mgf;
        CHECK(!mgf.open(path));
        CHECK(mgf.entries().size() == 3 && mgf.entries()[0].name == "BS_Text.mgText" &&
              mgf.entries()[2].time == 967765148);
        std::vector<uint8_t> out;
        CHECK(!mgf.read("bs_text.MGTEXT", out) && text(out) == "some text");
        CHECK(!mgf.read("Data.mak", out) && out.empty());
        CHECK(!mgf.read("msn00.mgText", out) && text(out) == "a");
        CHECK(mgf.has("MSN00.mgtext") && !mgf.has("msn01.mgText") && mgf.read("msn01.mgText", out));
        CHECK(mgf.list().size() == 3);

        MgfArchive fromBytes;
        CHECK(!fromBytes.openBytes(bytes, "test") && !fromBytes.read("BS_Text.mgText", out) &&
              text(out) == "some text");
    }
}

// Not an archive, another version, cut short, an entry past its end: refused.
void testDamaged(const std::filesystem::path &tmp) {
    std::vector<uint8_t> bytes = makeArchive({{"a.ini", "[x]"}});
    MgfArchive mgf;
    std::vector<uint8_t> other = bytes;
    writeLE16(other.data() + 6, 2);
    CHECK(mgf.openBytes(other, "version 1.2"));
    test::writeFile(tmp / "text.mgf", std::vector<uint8_t>(64, 'x'));
    CHECK(mgf.open(tmp / "text.mgf"));
    std::vector<uint8_t> cut(bytes.begin(), bytes.end() - 1);
    test::writeFile(tmp / "cut.mgf", cut);
    CHECK(mgf.open(tmp / "cut.mgf"));
    writeLE32(bytes.data() + 0x18 + 4, 1000);
    CHECK(mgf.openBytes(bytes, "long entry"));
    CHECK(mgf.open(tmp / "missing.mgf"));
}

} // namespace

static const reluva::test::Suite kSuite("surfacethunder.unit.mgf",
                                        {
                                            {"read", [](const std::filesystem::path &tmp) { testRead(tmp); }},
                                            {"damaged", [](const std::filesystem::path &tmp) { testDamaged(tmp); }},
                                        });
