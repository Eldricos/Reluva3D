// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director's unit tests: the map of a movie's or a cast's file.

#include "engines/director/formats/movie_file.h"

#include "tests/engines/director/install.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void testChunks(const std::filesystem::path &tmp) {
    const director::test::Bytes bytes =
        director::test::makeMovieFile("MC95", {{"CASt", test::toBytes("abc")}, {"BITD", test::toBytes("de")}});
    test::writeFile(tmp / "a.cxt", bytes);
    director::MovieFile file;
    CHECK(!file.open(tmp / "a.cxt") && file.isCast());
    const std::vector<director::MovieFile::Chunk> &chunks = file.chunks();
    CHECK(chunks.size() == 6);
    if (chunks.size() != 6)
        return;
    CHECK(chunks[0].name == "RIFX" && chunks[1].name == "imap" && chunks[2].name == "mmap");
    // An odd length is followed by a byte that isn't counted.
    CHECK(chunks[3].name == "CASt" && chunks[3].size == 3 && bytes[chunks[3].offset] == 'a');
    CHECK(chunks[4].name == "BITD" && chunks[4].size == 2 && bytes[chunks[4].offset] == 'd');
    CHECK(chunks[5].name.empty());
    test::writeFile(tmp / "b.dxr", director::test::makeMovieFile("MV93", {}));
    CHECK(!file.open(tmp / "b.dxr") && !file.isCast() && file.chunks().size() == 4);
}

// Battlegammon.dxr itself ends a byte before its header says.
void testLastByte(const std::filesystem::path &tmp) {
    director::test::Bytes bytes = director::test::makeMovieFile("MV93", {{"STXT", test::toBytes("abc")}});
    bytes.pop_back();
    test::writeFile(tmp / "short.dxr", bytes);
    director::MovieFile file;
    CHECK(!file.open(tmp / "short.dxr"));
    bytes.pop_back();
    test::writeFile(tmp / "short.dxr", bytes);
    CHECK(file.open(tmp / "short.dxr").message == "is cut short" && file.chunks().empty());
}

void testDamaged(const std::filesystem::path &tmp) {
    const director::test::Bytes whole = director::test::makeMovieFile("MV93", {{"STXT", test::toBytes("abcd")}});
    director::MovieFile file;
    // Cut anywhere, it says so and doesn't read past the end.
    for (size_t size = 0; size + 1 < whole.size(); ++size) {
        test::writeFile(tmp / "cut.dxr", {whole.begin(), whole.begin() + ptrdiff_t(size)});
        CHECK(file.open(tmp / "cut.dxr"));
    }
    const auto with = [&](size_t at, uint32_t value) {
        director::test::Bytes bytes = whole;
        writeLE32(bytes.data() + at, value);
        test::writeFile(tmp / "damaged.dxr", bytes);
        return file.open(tmp / "damaged.dxr").message;
    };
    constexpr size_t kMap = 44;
    constexpr size_t kRecord = kMap + 8 + 24 + size_t{3} * 20; // the text's
    CHECK(with(0, 0).find("isn't a Director") != std::string::npos);
    CHECK(with(8, 0).find("isn't a Director") != std::string::npos);
    CHECK(with(24, 0xffffffff).find("no map") != std::string::npos);
    CHECK(with(kMap + 8 + 8, 0xffffffff).find("damaged map") != std::string::npos);
    CHECK(with(kMap + 4, 0xffffffff).find("damaged map") != std::string::npos);
    CHECK(with(kRecord + 4, 0xffffffff) == "has a damaged chunk, number 3");
    CHECK(with(kRecord + 8, 0xfffffff0) == "has a damaged chunk, number 3");
    CHECK(with(kRecord + 8, 0) == "has a damaged chunk, number 3");
    CHECK(file.open(tmp / "none.dxr").message == "can't be read");
}

} // namespace

static const reluva::test::Suite kSuite("director.unit.movie_file", {
                                                                        {"chunks", testChunks},
                                                                        {"last byte", testLastByte},
                                                                        {"damaged", testDamaged},
                                                                    });
