// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Factor 5's unit tests: the game's two archives, and the set of files in
// them, built here with contents of the tests' own.
//
//   reluva-tests factor5.unit.archives

#include "engines/factor5/formats/bundle.h"
#include "engines/factor5/formats/data_archive.h"
#include "engines/factor5/game_files.h"

#include "common/bytes.h"
#include "tests/engines/factor5/fixtures.h"
#include "tests/support/test.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::factor5;
using namespace reluva::factor5::testing;

namespace {

namespace stdfs = std::filesystem;
using Bytes = std::vector<uint8_t>;

Bytes bytesOf(const std::string &s) {
    return {s.begin(), s.end()};
}

void append(Bytes &out, const Bytes &more) {
    out.insert(out.end(), more.begin(), more.end());
}

Bytes directoryEntry(uint32_t offset, uint32_t size, uint8_t flags, uint16_t count, const std::string &name) {
    Bytes e(kDataEntrySize);
    writeLE32(&e[0], offset);
    writeLE32(&e[4], size);
    e[12] = flags;
    writeLE16(&e[14], uint16_t(count * kDataEntrySize));
    std::copy(name.begin(), name.end(), e.begin() + 16);
    return e;
}

/** One section, "data": `a`, the folder `sub` with `b` and the folder `deep` with `c`, then `d`. */
std::vector<test::IsoEntry> makeData(uint16_t deepCount = 2) {
    Bytes section(32);
    append(section, bytesOf("AABBBCD!"));
    const size_t directory = section.size();
    append(section, directoryEntry(32, 2, 0, 0, "a"));
    append(section, directoryEntry(34, 4, kDataFolder, 4, "sub"));
    append(section, directoryEntry(34, 3, 0, 0, "b"));
    append(section, directoryEntry(37, 1, kDataFolder, deepCount, "deep"));
    append(section, directoryEntry(37, 1, 0, 0, "sixteen_letters!"));
    append(section, directoryEntry(38, 2, 2, 0, "d"));
    writeLE32(&section[0], uint32_t(directory));
    writeLE32(&section[4], uint32_t(section.size() - directory));
    Bytes list = bytesOf("data");
    list.resize(kDataSectionSize);
    return {{"DATA/OUT/DATA.HDR", list}, {"DATA/OUT/DATA.DAT", section}};
}

/** A bundle of `files`, holding them or only listing them. */
Bytes makeBundle(const std::vector<std::pair<std::string, std::string>> &files, bool holds) {
    constexpr uint8_t kKey = 0xaa;
    Bytes index(kBundleEntries + files.size() * kBundleEntrySize);
    writeLE16(&index[kBundleCount], uint16_t(files.size()));
    index[kBundleKey] = kKey;
    Bytes contents;
    for (size_t i = 0; i < files.size(); ++i) {
        uint8_t *entry = &index[kBundleEntries + i * kBundleEntrySize];
        std::copy(files[i].first.begin(), files[i].first.end(), entry);
        for (size_t c = 0; c < kBundleNameSize; ++c)
            entry[c] ^= kKey;
        writeLE32(entry + kBundleNameSize, uint32_t(files[i].second.size()));
        writeLE32(entry + kBundleNameSize + 4, uint32_t(contents.size()));
        append(contents, bytesOf(files[i].second));
    }
    const auto chunk = [](const char *name, const Bytes &data) {
        Bytes out = bytesOf(name);
        out.resize(kBundleChunkHeader);
        writeBE32(&out[4], uint32_t(data.size()));
        append(out, data);
        return out;
    };
    Bytes inner = chunk("BNHD", index);
    if (holds)
        append(inner, chunk("BNDT", contents));
    return chunk("BUND", inner);
}

void testData(const stdfs::path &tmp) {
    writeFiles(tmp, makeData());
    DataArchive data;
    CHECK(!data.open(tmp / "DATA/OUT/DATA.HDR", tmp / "DATA/OUT/DATA.DAT"));
    CHECK(data.list() ==
          std::vector<std::string>({"data/a", "data/sub/b", "data/sub/deep/sixteen_letters!", "data/d"}));
    CHECK(data.describe() == "DATA.DAT");
    Bytes out;
    CHECK(!data.read("DATA\\SUB\\B", out));
    CHECK(out == bytesOf("BBB"));
    CHECK(!data.read("data/sub/deep/sixteen_letters!", out));
    CHECK(out == bytesOf("C"));
    CHECK(!data.has("data/sub"));
    CHECK(data.read("data/b", out));

    // A folder reaching past the one it's in.
    writeFiles(tmp / "folder", makeData(3));
    CHECK(data.open(tmp / "folder/DATA/OUT/DATA.HDR", tmp / "folder/DATA/OUT/DATA.DAT"));
    // A file cut short.
    std::vector<test::IsoEntry> files = makeData();
    files[1].data.resize(files[1].data.size() - 1);
    writeFiles(tmp / "short", files);
    CHECK(data.open(tmp / "short/DATA/OUT/DATA.HDR", tmp / "short/DATA/OUT/DATA.DAT"));
    CHECK(data.open(tmp / "none.hdr", tmp / "none.dat"));
}

void testBundle(const stdfs::path &tmp) {
    const std::vector<std::pair<std::string, std::string>> files = {{"\\GAME\\A.S", "one"}, {"\\GAME\\B.TGA", "two!"}};
    writeFiles(tmp, {{"full", makeBundle(files, true)}, {"index", makeBundle(files, false)}});
    BundleArchive bundle;
    CHECK(!bundle.open(tmp / "full"));
    CHECK(bundle.holdsFiles());
    CHECK(bundle.list() == std::vector<std::string>({"\\GAME\\A.S", "\\GAME\\B.TGA"}));
    Bytes out;
    CHECK(!bundle.read("\\game\\b.tga", out));
    CHECK(out == bytesOf("two!"));

    CHECK(!bundle.open(tmp / "index"));
    CHECK(!bundle.holdsFiles());
    CHECK(bundle.has("\\GAME\\A.S"));
    CHECK(bundle.read("\\GAME\\A.S", out));

    Bytes cut = makeBundle(files, true);
    cut.pop_back();
    writeFiles(tmp, {{"cut", cut}, {"other", bytesOf("BUNDLE, or so it says")}});
    CHECK(bundle.open(tmp / "cut"));
    CHECK(bundle.open(tmp / "other"));
}

void testFiles(const stdfs::path &tmp) {
    std::vector<test::IsoEntry> files = makeData();
    files.push_back({"BUNDLE.000", makeBundle({{"\\GAME\\A.S", "one"}}, true)});
    files.push_back({"BUNDLE.001", makeBundle({{"\\GAME\\B.TGA", "two"}}, false)});
    files.push_back({"ROGUE/DATA/BUNDLE.000", makeBundle({{"\\GAME\\A.S", "one"}}, false)});
    files.push_back({"ROGUE/DATA/BUNDLE.001", makeBundle({{"\\GAME\\B.TGA", "two"}}, true)});
    writeFiles(tmp, files);
    GameFiles game;
    CHECK(!game.open(tmp));
    // Four in the data, and each bundle's from the one that has them.
    CHECK(game.files().size() == 6);
    CHECK(game.ofKind(FileKind::kFrontEndScript).size() == 1);
    CHECK(game.ofKind(FileKind::kImage).size() == 1);
    Bytes out;
    CHECK(!game.read("\\GAME\\B.TGA", out));
    CHECK(out == bytesOf("two"));
    CHECK(!game.find("data/none"));
    CHECK(game.open(tmp / "ROGUE"));
}

void testKinds(const stdfs::path &) {
    CHECK(kindOf("data/level/lv_0/hmp") == FileKind::kLandscape);
    CHECK(kindOf("data/level/lv_0_TEX") == FileKind::kTextureList);
    CHECK(kindOf("data/level/lv_0_TEXT") == FileKind::kLandscapeTextures);
    CHECK(kindOf("data/sound/sdir_SND") == FileKind::kSampleList);
    CHECK(kindOf("data/sound/pool_SND") == FileKind::kSoundLibrary);
    CHECK(kindOf("data/fonts/normal") == FileKind::kPicture);
    CHECK(kindOf("data/ov/radar") == FileKind::kSprites);
    CHECK(kindOf("data2/thing_HOB") == FileKind::kModels);
    CHECK(kindOf("\\GAME\\SCREEN.SLB") == FileKind::kLayout);
    CHECK(kindOf("\\GAME\\SCREEN.TXT") == FileKind::kUnknown);
}

} // namespace

static const reluva::test::Suite kSuite("factor5.unit.archives", {
                                                                     {"the game's data", testData},
                                                                     {"bundles", testBundle},
                                                                     {"the set of files", testFiles},
                                                                     {"kinds of file", testKinds},
                                                                 });
