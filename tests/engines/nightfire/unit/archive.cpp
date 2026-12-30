// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// James Bond 007: Nightfire's unit tests for its archive, bond/assets.007,
// on small archives built here with made-up files: reading a tree of
// stored and compressed files, looking names up in any case, and refusing
// archives damaged in each way the reader checks.

#include "engines/nightfire/formats/assets.h"
#include "engines/nightfire/game_files.h"

#include "tests/engines/nightfire/archive_writer.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::nightfire;
using nightfire::test::ArchiveFile;
using nightfire::test::ArchiveFolder;
using nightfire::test::ArchiveLayout;
using nightfire::test::buildArchive;
using nightfire::test::bytesOf;

namespace {

// Big enough for the compressed file to take two of the stored deflate blocks.
std::vector<uint8_t> bigFile() {
    std::vector<uint8_t> data(70000);
    for (size_t i = 0; i < data.size(); ++i)
        data[i] = uint8_t(i * 7 + i / 251);
    return data;
}

// A file at the root, stored; a compressed one two folders down; and an
// empty folder, as the retail archive's movies folder is.
ArchiveFolder sampleTree() {
    ArchiveFolder deep{"Deep", {{"Level.BSP", bigFile(), true}}, {}};
    ArchiveFolder maps{"Maps", {{"list.txt", bytesOf("made-up list"), false}}, {deep}};
    return {"ROOT", {{"readme.txt", bytesOf("not the game's"), false}}, {maps, {"movies", {}, {}}}};
}

std::filesystem::path writeArchive(const std::filesystem::path &tmp, const std::vector<uint8_t> &bytes) {
    const std::filesystem::path path = tmp / "assets.007";
    reluva::test::writeFile(path, bytes);
    return path;
}

void put32(std::vector<uint8_t> &bytes, size_t at, uint32_t value) {
    for (int i = 0; i < 4; ++i)
        bytes[at + size_t(i)] = uint8_t(value >> (8 * i));
}

// The archive refuses `bytes` when opened, saying `why`.
void checkRefused(const std::filesystem::path &tmp, const std::vector<uint8_t> &bytes, const std::string &why) {
    AssetsArchive archive;
    const Error err = archive.open(writeArchive(tmp, bytes));
    if (!err)
        return reluva::test::fail("opened, not refused for " + why);
    if (err.message.find(why) == std::string::npos)
        reluva::test::fail("refused, but not for \"" + why + "\": " + err.message);
    CHECK(archive.entries().empty() && archive.list().empty());
}

// It opens, but reading the compressed file fails, saying `why`.
void checkUnreadable(const std::filesystem::path &tmp, const std::vector<uint8_t> &bytes, const std::string &why) {
    AssetsArchive archive;
    if (Error err = archive.open(writeArchive(tmp, bytes)))
        return reluva::test::fail("refused at open: " + err.message);
    std::vector<uint8_t> out;
    const Error err = archive.read("maps/deep/level.bsp", out);
    if (!err)
        return reluva::test::fail("the damaged file read, not refused for " + why);
    if (err.message.find(why) == std::string::npos || err.message.find("Maps/Deep/Level.BSP") == std::string::npos)
        reluva::test::fail("refused, but not naming the file and \"" + why + "\": " + err.message);
}

// Every file read back, stored and compressed, in the directory's order,
// with the folders, the depth and the directory's digest.
void testTree(const std::filesystem::path &tmp) {
    ArchiveLayout layout;
    const std::vector<uint8_t> bytes = buildArchive(sampleTree(), &layout);
    AssetsArchive archive;
    if (Error err = archive.open(writeArchive(tmp, bytes)))
        return reluva::test::fail(err.message);
    const std::vector<std::string> names = {"readme.txt", "Maps/list.txt", "Maps/Deep/Level.BSP"};
    CHECK(archive.list() == names);
    const std::vector<std::string> folders = {"", "Maps", "Maps/Deep", "movies"};
    CHECK(archive.folders() == folders);
    CHECK(archive.depth() == 2);
    const auto &entries = archive.entries();
    CHECK(entries.size() == 3);
    if (entries.size() != 3)
        return;
    CHECK(!entries[0].compressed && entries[0].size == 14 && entries[0].storedSize == 14);
    CHECK(entries[0].offset == layout.directoryEnd);
    CHECK(entries[2].compressed && entries[2].size == 70000 && entries[2].storedSize > 70000);
    CHECK(entries[2].offset == layout.directoryEnd + 14 + 12);

    std::vector<uint8_t> out;
    CHECK(!archive.read("readme.txt", out) && out == bytesOf("not the game's"));
    CHECK(!archive.read("Maps/list.txt", out) && out == bytesOf("made-up list"));
    CHECK(!archive.read(entries[2], out) && out == bigFile());

    Md5 md5;
    md5.update(bytes.data() + 8, layout.directoryEnd - 8);
    CHECK(archive.digest() == md5.digest());
}

// Names in any case, with '/' or '\' between folders, as the game's own lookup.
void testLookup(const std::filesystem::path &tmp) {
    AssetsArchive archive;
    if (Error err = archive.open(writeArchive(tmp, buildArchive(sampleTree()))))
        return reluva::test::fail(err.message);
    CHECK(archive.has("MAPS\\deep\\level.bsp") && archive.has("maps/DEEP/LEVEL.bsp") && archive.has("README.TXT"));
    const AssetsArchive::Entry *entry = archive.entry("maps\\Deep/LEVEL.BSP");
    CHECK(entry && entry->name == "Maps/Deep/Level.BSP");
    std::vector<uint8_t> out;
    CHECK(!archive.read("MAPS\\LIST.TXT", out) && out == bytesOf("made-up list"));
    // Folders aren't files, and names elsewhere aren't found.
    CHECK(!archive.has("maps") && !archive.has("movies") && !archive.has("list.txt") && !archive.has(""));
    const Error err = archive.read("maps/missing.txt", out);
    CHECK(err && err.message.find("maps/missing.txt isn't in") != std::string::npos);
}

void testBadHeader(const std::filesystem::path &tmp) {
    std::vector<uint8_t> bytes = buildArchive(sampleTree());
    put32(bytes, 4, 2);
    checkRefused(tmp, bytes, "its header is 1, 2, not 1, 3");
    checkRefused(tmp, {1, 0, 0, 0, 3, 0, 0, 0}, "too short for a header and a trailer");
}

// A byte of a name changed, the name still a name: only the digest tells.
void testBadDigest(const std::filesystem::path &tmp) {
    ArchiveLayout layout;
    std::vector<uint8_t> bytes = buildArchive(sampleTree(), &layout);
    bytes[layout.nameAt[0] + 4] = 'R';
    checkRefused(tmp, bytes, "its directory's MD5 isn't the one in its trailer");
    // The trailer's length field, too.
    bytes = buildArchive(sampleTree());
    put32(bytes, bytes.size() - 20, 15);
    checkRefused(tmp, bytes, "its trailer gives a digest of 15 bytes, not 16");
}

// Cut short in its data, and in its directory.
void testCutShort(const std::filesystem::path &tmp) {
    ArchiveLayout layout;
    const std::vector<uint8_t> whole = buildArchive(sampleTree(), &layout);
    std::vector<uint8_t> bytes(whole.begin(), whole.end() - 10);
    checkRefused(tmp, bytes, "its files' stored sizes come to 70042 bytes, but 70032 lie between");
    bytes.resize(bytes.size() - 40000);
    checkRefused(tmp, bytes, "Maps/Deep/Level.BSP runs past the end of the archive's data");
    bytes.assign(whole.begin(), whole.begin() + std::ptrdiff_t(layout.nameAt[2]) + 20);
    checkRefused(tmp, bytes, "");
}

// The compressed file's zlib stream damaged: its header, a byte of its data
// (which only the Adler-32 tells), and its first block's type.
void testBadZlib(const std::filesystem::path &tmp) {
    ArchiveLayout layout;
    const std::vector<uint8_t> whole = buildArchive(sampleTree(), &layout);
    const size_t stream = layout.directoryEnd + 14 + 12;
    std::vector<uint8_t> bytes = whole;
    bytes[stream] = 0x77;
    checkUnreadable(tmp, bytes, "Not a zlib stream");
    bytes = whole;
    bytes[stream + 2 + 5 + 100] ^= 0xff;
    checkUnreadable(tmp, bytes, "Adler-32");
    bytes = whole;
    bytes[stream + 2] = 0x06; // block type 3, which deflate reserves
    checkUnreadable(tmp, bytes, "");
}

// The compressed file's unpacked size one more, and one less, than its
// stream gives.
void testWrongSize(const std::filesystem::path &tmp) {
    ArchiveLayout layout;
    const std::vector<uint8_t> whole = buildArchive(sampleTree(), &layout);
    const size_t sizeAt = layout.nameAt[2] + 4 + 9 + 1;
    for (uint32_t size : {70001u, 69999u}) {
        std::vector<uint8_t> bytes = whole;
        put32(bytes, sizeAt, size);
        // The size is in the directory, so its digest is made again.
        Md5 md5;
        md5.update(bytes.data() + 8, layout.directoryEnd - 8);
        const auto digest = md5.digest();
        std::copy(digest.begin(), digest.end(), bytes.end() - 16);
        checkUnreadable(tmp, bytes, "");
    }
}

// Each bound of the directory: a name running past the end, one too long,
// a stored file whose sizes differ, sizes that don't fill the data, a
// name pool that doesn't fit the names, a flag that isn't 0 or 1, an
// unpacked size deflate can't reach, a folder without a name, a name that
// would leave its folder, and folders nested too deep.
void testBounds(const std::filesystem::path &tmp) {
    ArchiveLayout layout;
    const std::vector<uint8_t> whole = buildArchive(sampleTree(), &layout);
    std::vector<uint8_t> bytes = whole;
    put32(bytes, layout.nameAt[2], 250);
    bytes.resize(layout.nameAt[2] + 4 + 100 + 20);
    checkRefused(tmp, bytes, "runs past the end of the file");
    // Into the trailer, though not past the file's end.
    bytes = whole;
    put32(bytes, layout.nameAt[2], 250);
    bytes.resize(layout.nameAt[2] + 4 + 250 + 10);
    checkRefused(tmp, bytes, "runs past the end of the file");

    bytes = whole;
    put32(bytes, layout.nameAt[0], 256);
    checkRefused(tmp, bytes, "is 256 characters long, more than 255");

    bytes = whole;
    put32(bytes, layout.nameAt[0] + 4 + 10 + 1, 15);
    checkRefused(tmp, bytes, "readme.txt is stored, but its sizes differ: 15 unpacked, 14 stored");

    bytes = whole;
    const size_t storedAt = layout.nameAt[2] + 4 + 9 + 5;
    put32(bytes, storedAt, uint32_t(whole.size() - 20 - layout.directoryEnd - 26 - 1));
    checkRefused(tmp, bytes, "lie between its directory and its trailer");

    bytes = whole;
    put32(bytes, 8 + 4 + 4 + 4, 10);
    checkRefused(tmp, bytes, "the root folder's name pool is 10 bytes, not the 11 its files' names need");

    bytes = whole;
    bytes[layout.nameAt[0] + 4 + 10] = 2;
    checkRefused(tmp, bytes, "readme.txt's compressed flag is 2, not 0 or 1");

    // A compressed file claiming more than deflate could make of it, which
    // isn't given the memory.
    bytes = whole;
    put32(bytes, layout.nameAt[2] + 4 + 9 + 1, 0xffffffff);
    checkRefused(tmp, bytes, "Maps/Deep/Level.BSP can't unpack to 4294967295 bytes from 70016");

    ArchiveFolder unnamed{"ROOT", {}, {{"", {}, {}}}};
    checkRefused(tmp, buildArchive(unnamed), "a folder at byte 28 has no name");

    ArchiveFolder outside{"ROOT", {{"..", bytesOf("x"), false}}, {}};
    checkRefused(tmp, buildArchive(outside), "isn't one a file can have");
    outside.files[0].name = "a\\b";
    checkRefused(tmp, buildArchive(outside), "isn't one a file can have");

    for (int depth : {AssetsArchive::kMaxDepth, AssetsArchive::kMaxDepth + 1}) {
        ArchiveFolder nested{"ROOT", {}, {}};
        ArchiveFolder *at = &nested;
        for (int level = 0; level < depth; ++level) {
            at->folders.push_back({"d", {}, {}});
            at = &at->folders.back();
        }
        AssetsArchive archive;
        if (depth == AssetsArchive::kMaxDepth)
            CHECK(!archive.open(writeArchive(tmp, buildArchive(nested))) && archive.depth() == depth);
        else
            checkRefused(tmp, buildArchive(nested), "is nested more than 32 deep");
    }
}

// The game's files: bond/'s loose ones over the archive's, in any case.
void testLooseFirst(const std::filesystem::path &tmp) {
    const std::filesystem::path bond = tmp / "install" / "Bond";
    reluva::test::writeFile(bond / "Assets.007", buildArchive(sampleTree()));
    reluva::test::writeFile(bond / "maps" / "LIST.TXT", bytesOf("a loose list"));
    reluva::test::writeFile(bond / "extra.cfg", bytesOf("a player's own"));
    SearchSet files;
    if (Error err = openGameFiles(tmp / "install", files))
        return reluva::test::fail(err.message);
    std::vector<uint8_t> out;
    CHECK(!files.read("Maps\\List.txt", out) && out == bytesOf("a loose list"));
    CHECK(!files.read("readme.txt", out) && out == bytesOf("not the game's"));
    CHECK(!files.read("maps/deep/level.bsp", out) && out == bigFile());
    CHECK(!files.read("EXTRA.CFG", out) && out == bytesOf("a player's own"));
    const Archive *from = files.find("maps/list.txt");
    CHECK(from && dynamic_cast<const DirectoryArchive *>(from));
    CHECK(files.size() == 2 && files.list().size() == 5); // the archive itself among the loose files

    // Without the archive, the loose files alone.
    std::filesystem::remove(bond / "Assets.007");
    CHECK(!openGameFiles(tmp / "install", files) && files.size() == 1 && files.has("extra.cfg"));

    // A damaged archive, or no bond folder, fails, and leaves nothing.
    std::vector<uint8_t> damaged = buildArchive(sampleTree());
    damaged[4] = 2;
    reluva::test::writeFile(bond / "assets.007", damaged);
    Error err = openGameFiles(tmp / "install", files);
    CHECK(err && err.message.find("its header is 1, 2") != std::string::npos && files.size() == 0);
    err = openGameFiles(tmp, files);
    CHECK(err && err.message.find("No bond folder") != std::string::npos && files.size() == 0);
}

// Damaged copies, refused or read as far as they go, never crash or hang.
void testDamaged(const std::filesystem::path &tmp) {
    reluva::test::eachDamaged(buildArchive(sampleTree()), 300, [&](const std::vector<uint8_t> &bytes) {
        AssetsArchive archive;
        if (archive.open(writeArchive(tmp, bytes)))
            return;
        std::vector<uint8_t> out;
        for (const AssetsArchive::Entry &e : archive.entries())
            (void)archive.read(e, out);
    });
}

} // namespace

static const reluva::test::Suite
    kSuite("nightfire.unit.archive",
           {
               {"tree", [](const std::filesystem::path &tmp) { testTree(tmp); }},
               {"lookup in any case", [](const std::filesystem::path &tmp) { testLookup(tmp); }},
               {"bad header", [](const std::filesystem::path &tmp) { testBadHeader(tmp); }},
               {"bad digest", [](const std::filesystem::path &tmp) { testBadDigest(tmp); }},
               {"cut short", [](const std::filesystem::path &tmp) { testCutShort(tmp); }},
               {"bad zlib stream", [](const std::filesystem::path &tmp) { testBadZlib(tmp); }},
               {"wrong unpacked size", [](const std::filesystem::path &tmp) { testWrongSize(tmp); }},
               {"directory bounds", [](const std::filesystem::path &tmp) { testBounds(tmp); }},
               {"loose files first", [](const std::filesystem::path &tmp) { testLooseFirst(tmp); }},
               {"damaged copies", [](const std::filesystem::path &tmp) { testDamaged(tmp); }},
           });
