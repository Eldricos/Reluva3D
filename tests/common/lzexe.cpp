// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Programs packed by LZEXE 0.91, made here.
//
//   reluva-tests common.unit.lzexe

#include "common/lzexe.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

using Bytes = std::vector<uint8_t>;

/** Writes the packed data: bits into words, each placed where its first bit is needed. */
class PackedWriter {
public:
    PackedWriter() { startWord(); }

    PackedWriter &bits(const std::string &bits) {
        for (const char bit : bits) {
            data[_word + _used / 8] |= uint8_t((bit - '0') << (_used % 8));
            if (++_used == 16)
                startWord();
        }
        return *this;
    }
    PackedWriter &bytes(const Bytes &bytes) {
        data.insert(data.end(), bytes.begin(), bytes.end());
        return *this;
    }
    PackedWriter &literals(const std::string &text) {
        for (const char c : text)
            bits("1").bytes({uint8_t(c)});
        return *this;
    }

    Bytes data;

private:
    void startWord() {
        _word = data.size();
        _used = 0;
        data.resize(data.size() + 2);
    }

    size_t _word = 0;
    size_t _used = 0;
};

/** A packed program: a header of 2 paragraphs, the data, and the unpacker's first words. */
Bytes makeProgram(Bytes packed) {
    packed.resize((packed.size() + 15) / 16 * 16);
    const size_t paragraphs = packed.size() / 16;
    Bytes file(32);
    file[0] = 'M';
    file[1] = 'Z';
    file[8] = 2;
    file[22] = uint8_t(paragraphs);
    const std::string mark = "LZ91";
    std::copy(mark.begin(), mark.end(), file.begin() + 28);
    file.insert(file.end(), packed.begin(), packed.end());
    file.resize(file.size() + 16);
    file[file.size() - 8] = uint8_t(paragraphs);
    return file;
}

/** What it unpacks to, or "failed". */
std::string unpacked(const Bytes &file, size_t maxSize = 1000) {
    Bytes image;
    if (unpackLzexe(file, image, maxSize))
        return "failed";
    return {image.begin(), image.end()};
}

/** Each kind of thing the data can hold, past the first word of bits. */
Bytes everyKind() {
    PackedWriter out;
    out.literals("abc");
    out.bits("0001").bytes({0xfd});             // 3 from 3 back
    out.bits("01").bytes({0xfa, 0xf8 | 2});     // 4 from 6 back
    out.bits("01").bytes({0xff, 0xf8, 1});      // nothing, for the unpacker
    out.bits("01").bytes({0xff, 0xf8, 9});      // 10 from 1 back
    out.literals("the end, after a word more"); // whose bits begin among the bytes
    out.bits("01").bytes({0, 0, 0});
    return std::move(out.data);
}

void testUnpack() {
    CHECK(unpacked(makeProgram(everyKind())) == "abcabcabca"
                                                "aaaaaaaaaa"
                                                "the end, after a word more");
}

void testDamaged() {
    const Bytes good = makeProgram(everyKind());
    CHECK(isLzexe(good));
    CHECK(unpacked(good, 20) == "failed");
    Bytes other = good;
    other[31] = '0';
    CHECK(!isLzexe(other) && unpacked(other) == "failed");
    CHECK(!isLzexe({}) && !isLzexe(std::span(good).first(31)));
    PackedWriter early;
    early.literals("a").bits("0000").bytes({0xfe});
    CHECK(unpacked(makeProgram(early.data)) == "failed");
    for (size_t size = 0; size < good.size() - 6; ++size)
        CHECK(unpacked(Bytes(good.begin(), good.begin() + ptrdiff_t(size))) == "failed");
    for (size_t at = 0; at < good.size(); ++at) {
        Bytes damaged = good;
        damaged[at] ^= 0xff;
        unpacked(damaged); // whatever comes of it, nothing is read outside
    }
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.lzexe",
                                        {
                                            {"unpack", [](const std::filesystem::path &) { testUnpack(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                        });
