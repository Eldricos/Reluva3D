// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: the ucfb container, on files built here.

#include "engines/zero/formats/ucfb.h"

#include "common/stream.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::zero;

namespace {

using Data = std::vector<uint8_t>;

constexpr uint32_t kScript = tagLE('s', 'c', 'r', '_');
constexpr uint32_t kName = tagLE('N', 'A', 'M', 'E');
constexpr uint32_t kInfo = tagLE('I', 'N', 'F', 'O');
constexpr uint32_t kLevel = tagLE('l', 'v', 'l', '_');
constexpr uint32_t kUcfb = tagLE('u', 'c', 'f', 'b');

Data bytes(const std::string &text) {
    return {text.begin(), text.end()};
}

// A chunk padded to a multiple of 4, as within a file.
Data chunk(uint32_t tag, const Data &data) {
    MemoryWriteStream out;
    out.writeUint32LE(tag);
    out.writeUint32LE(uint32_t(data.size()));
    out.write(data.data(), uint32_t(data.size()));
    while (out.size() % 4)
        out.writeByte(0);
    return out.data();
}

Data join(Data a, const Data &b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

Data level(uint32_t name, const Data &chunks, uint32_t size) {
    MemoryWriteStream out;
    out.writeUint32LE(name);
    out.writeUint32LE(size);
    out.write(chunks.data(), uint32_t(chunks.size()));
    return chunk(kLevel, out.data());
}

void testChunks() {
    // Both parts need padding, which their sizes leave out.
    const Data script =
        chunk(kScript, join(chunk(kName, bytes(std::string("ab\0", 3))), chunk(kInfo, {7, 0, 0, 0, 9})));
    const Data file = chunk(kUcfb, join(script, chunk(tagLE('_', 'p', 'a', 'd'), {})));
    UcfbReader reader;
    CHECK(!openUcfb(file, reader));
    UcfbChunk found;
    CHECK(reader.next(found) && found.tag == kScript && holdsChunks(found, 0));
    UcfbReader inside(found);
    UcfbChunk part;
    CHECK(inside.next(part) && part.tag == kName && part.size == 3 && part.text() == "ab" && part.text(3).empty());
    CHECK(inside.next(part) && part.tag == kInfo && part.u32(0) == 7 && part.u32(2) == 0);
    CHECK(!inside.next(part) && !inside.err());
    CHECK(reader.next(found) && tagText(found.tag) == "_pad" && found.size == 0);
    CHECK(!reader.next(found) && !reader.err());

    UcfbReader again;
    CHECK(!openUcfb(file, again) && again.find(tagLE('_', 'p', 'a', 'd'), found) && !again.find(kScript, found));
}

void testBroken() {
    UcfbReader reader;
    CHECK(openUcfb({}, reader));
    CHECK(openUcfb(chunk(kScript, {}), reader));
    Data file = chunk(kUcfb, chunk(kName, {1, 2, 3, 4}));
    Data cut = file;
    cut.pop_back();
    CHECK(openUcfb(cut, reader));

    // A chunk said to be longer than its parent, and one of half a header.
    file[12] = 5;
    UcfbChunk found;
    CHECK(!openUcfb(file, reader) && !reader.next(found) && reader.err());
    file = chunk(kUcfb, {1, 2, 3, 4});
    CHECK(!openUcfb(file, reader) && !reader.next(found) && reader.err());
    file[4] = 0;
    file.resize(8);
    CHECK(!openUcfb(file, reader) && !reader.next(found) && !reader.err());
    // A size that would wrap around.
    file = chunk(kUcfb, chunk(kName, {}));
    file[12] = file[13] = file[14] = file[15] = 0xff;
    CHECK(!openUcfb(file, reader) && !reader.next(found) && reader.err());
}

void testLevel() {
    const Data script = chunk(kScript, {});
    const auto open = [](const Data &data, UcfbChunk &found) {
        UcfbReader reader;
        CHECK(!openUcfb(data, reader) && reader.next(found));
        return UcfbReader(found);
    };
    UcfbChunk found;
    UcfbChunk part;
    const Data file = chunk(kUcfb, level(hashName("tat1a"), script, 8));
    UcfbReader inside = open(file, found);
    CHECK(holdsChunks(found, 0) && levelName(found) == hashName("TAT1A"));
    CHECK(inside.next(part) && part.tag == kScript && !inside.next(part) && !inside.err());

    const Data wrong = chunk(kUcfb, level(1, script, 12));
    UcfbReader broken = open(wrong, found);
    CHECK(!broken.next(part) && broken.err());
    const Data tiny = chunk(kUcfb, chunk(kLevel, {1, 0, 0, 0}));
    CHECK(open(tiny, found).err());
}

void testTags() {
    // FNV-1a's published value for "foobar".
    CHECK(hashName("foobar") == 0xbf9cf968 && hashName("FooBar") == hashName("foobar"));
    CHECK(tagText(kScript) == "scr_" && tagText(0x5e262256) == "0x5e262256");
    // As letters it would be "emo_".
    CHECK(hashName("Stream") == tagLE('e', 'm', 'o', '_') && tagText(hashName("Stream")) == "Stream");

    // The same tag holds chunks in one place and values in another.
    const UcfbChunk info{kInfo, nullptr, 0};
    CHECK(holdsChunks(info, tagLE('i', 'n', 's', 't')) && !holdsChunks(info, tagLE('m', 'o', 'd', 'l')));
    const Data animation = {'F', 'F', 'A', 'Z'};
    const uint32_t binary = tagLE('B', 'I', 'N', '_');
    CHECK(holdsChunks({binary, animation.data(), 4}, 0) && !holdsChunks({binary, animation.data(), 3}, 0));
}

// An animation's chunk is followed by two bytes that aren't one.
void testAnimation() {
    const uint32_t animation = tagLE('F', 'F', 'A', 'Z');
    const Data data = join(chunk(animation, {1, 2, 3, 4}), {0xd3, 0x04});
    UcfbReader reader({tagLE('B', 'I', 'N', '_'), data.data(), data.size()});
    UcfbChunk found;
    CHECK(reader.next(found) && found.tag == animation && found.size == 4);
    CHECK(!reader.next(found) && !reader.err());
}

} // namespace

static const reluva::test::Suite kSuite("zero.unit.ucfb",
                                        {
                                            {"chunks", [](const std::filesystem::path &) { testChunks(); }},
                                            {"broken files", [](const std::filesystem::path &) { testBroken(); }},
                                            {"nested level", [](const std::filesystem::path &) { testLevel(); }},
                                            {"animation", [](const std::filesystem::path &) { testAnimation(); }},
                                            {"tags", [](const std::filesystem::path &) { testTags(); }},
                                        });
