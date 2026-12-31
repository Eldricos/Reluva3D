// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Windows Help files (.hlp) made up for tests.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::test {

namespace helpfile {

// Little-endian values and bytes put together.
struct Bytes {
    std::vector<uint8_t> data;
    Bytes &u8(uint32_t v) { return put(v, 1); }
    Bytes &u16(uint32_t v) { return put(v, 2); }
    Bytes &u32(uint32_t v) { return put(v, 4); }
    Bytes &text(std::string_view s) {
        data.insert(data.end(), s.begin(), s.end());
        return *this;
    }
    Bytes &put(uint32_t v, int size) {
        for (int i = 0; i < size; ++i)
            data.push_back(uint8_t(v >> (i * 8)));
        return *this;
    }
};

// A B+ tree of one leaf.
inline Bytes oneLeafTree(int entries, const Bytes &leaf) {
    constexpr uint32_t kPage = 1024;
    Bytes tree;
    tree.u16(0x293b).u16(0x0402).u16(kPage).text(std::string(16, '\0'));
    tree.u16(0).u16(0).u16(0).u16(0xffff).u16(1).u16(1).u32(uint32_t(entries));
    tree.u16(0).u16(uint32_t(entries)).u16(0xffff).u16(0xffff);
    tree.data.insert(tree.data.end(), leaf.data.begin(), leaf.data.end());
    tree.data.resize(38 + kPage);
    return tree;
}

// The file around its internal files.
class Archive {
public:
    Archive() { _file.u32(0x00035f3f).u32(0).u32(~0u).u32(0); }
    /** In the order of their names. */
    void add(const std::string &name, const Bytes &body) {
        _names.text(name).u8(0).u32(uint32_t(_file.data.size()));
        ++_count;
        put(body);
    }
    std::vector<uint8_t> finish() {
        const auto directory = uint32_t(_file.data.size());
        put(oneLeafTree(_count, _names));
        const Bytes ends = Bytes{}.u32(directory).u32(~0u).u32(uint32_t(_file.data.size()));
        std::copy(ends.data.begin(), ends.data.end(), _file.data.begin() + 4);
        return _file.data;
    }

private:
    void put(const Bytes &body) {
        _file.u32(uint32_t(body.data.size()) + 9).u32(uint32_t(body.data.size())).u8(0);
        _file.data.insert(_file.data.end(), body.data.begin(), body.data.end());
    }

    Bytes _file;
    Bytes _names;
    int _count = 0;
};

} // namespace helpfile

/** A file of Windows 3.0's: three topics, the second with no title and longer than a block. */
inline std::vector<uint8_t> makeOldHelp() {
    using helpfile::Bytes;
    using helpfile::oneLeafTree;
    constexpr uint32_t kBlock = 2048;
    constexpr uint32_t kBlockHeader = 12;
    std::vector<uint8_t> records;
    std::vector<uint32_t> topics;
    uint32_t previous = 0;
    const auto place = [&] {
        const auto at = uint32_t(records.size());
        return at + kBlockHeader * (1 + at / (kBlock - kBlockHeader));
    };
    const auto record = [&](uint8_t type, const Bytes &data1, const std::string &data2, size_t unpacked) {
        const uint32_t from = place();
        const size_t start = records.size();
        const uint32_t size1 = 21 + uint32_t(data1.data.size());
        Bytes head;
        head.u32(size1 + uint32_t(data2.size())).u32(uint32_t(unpacked)).u32(previous).u32(0).u32(size1).u8(type);
        records.insert(records.end(), head.data.begin(), head.data.end());
        records.insert(records.end(), data1.data.begin(), data1.data.end());
        records.insert(records.end(), data2.begin(), data2.end());
        previous = place() - from;
        for (size_t i = 0; i < 4; ++i)
            records[start + 12 + i] = uint8_t(previous >> (i * 8));
    };
    const auto topic = [&](const std::string &title) {
        topics.push_back(place());
        record(2, Bytes{}.u32(0).u32(~0u).u32(~0u), title, title.size());
    };
    using namespace std::string_literals;
    const auto start = [] { return Bytes{}.u16(0).u32(0).u16(0); };
    // "the ants" and "nest " by phrases; a link by number round a picture, and one round words.
    topic("Ants (id=0x100)");
    record(1,
           start()
               .u8(0x82)
               .u8(0xe1)
               .u32(17)
               .u8(0x86)
               .u8(3)
               .u16(0x8008)
               .u16(0)
               .u16(0)
               .u8(0x89)
               .u8(0xe0)
               .u32(18)
               .u8(0x89)
               .u8(0x82)
               .u8(0xff),
           "\x01\x01\x01\x02\0\0\0\0\0to the \x01\x03\0\0\0"s, 28);
    topic("");
    const std::string words(3000, 'w');
    record(1, start().u8(0x82).u8(0xff), words + "\0\0"s, words.size() + 2);
    topic("Nest (id=0x200)");
    record(1, start().u8(0x82).u8(0xff), "Deep\0\0"s, 6);

    Bytes topicFile;
    for (size_t at = 0; at < records.size(); at += kBlock - kBlockHeader) {
        topicFile.u32(~0u).u32(at ? ~0u : 12).u32(~0u);
        const size_t end = std::min(records.size(), at + kBlock - kBlockHeader);
        topicFile.data.insert(topicFile.data.end(), records.begin() + std::ptrdiff_t(at),
                              records.begin() + std::ptrdiff_t(end));
    }
    Bytes map;
    map.u32(topics[0]).text(std::string(15 * 4, '\0')).u32(topics[0]).u32(topics[1]).u32(topics[2]);

    helpfile::Archive file;
    // Two pixels square, black but for one; 3.0's names for pictures have no bar.
    file.add("bm0", Bytes{}
                        .u16(0x706c)
                        .u16(1)
                        .u32(8)
                        .u8(5)
                        .u8(0)
                        .u16(0)
                        .u16(0)
                        .u8(2)
                        .u8(2)
                        .u16(4)
                        .u16(4)
                        .u16(0)
                        .u16(0)
                        .u16(8)
                        .u16(0)
                        .u32(28)
                        .u32(0)
                        .u16(0x40)
                        .u16(0));
    file.add("|CTXOMAP", Bytes{}.u16(2).u32(0x100).u32(topics[0]).u32(0x200).u32(topics[2]));
    file.add("|Phrases", Bytes{}.u16(2).u16(0x100).u16(6).u16(9).u16(13).text("theants"));
    file.add("|SYSTEM", Bytes{}.u16(0x036c).u16(15).u16(1).u32(0).u16(8).text("Ants"s + '\0'));
    file.add("|TOMAP", map);
    file.add("|TOPIC", topicFile);
    file.add("|TTLBTREE", oneLeafTree(2, Bytes{}.u32(topics[0]).text("Ants\0"s).u32(topics[2]).text("Nest\0"s)));
    return file.finish();
}

/**
 * A Multimedia Viewer book: a chapter "Guide" with a picture in the book and
 * a link to its section "Cows", which has a picture that isn't there, and
 * a topic only a link in that leads to.
 */
inline std::vector<uint8_t> makeViewerBook() {
    using helpfile::Bytes;
    using namespace std::string_literals;
    constexpr uint32_t kNoteHash = 0x1234;
    constexpr uint32_t kCowsHash = 0x5678;
    Bytes topicFile;
    topicFile.u32(~0u).u32(12).u32(~0u);
    const auto record = [&](uint8_t type, const Bytes &layout, const std::string &words, uint32_t unpacked,
                            bool last = false) {
        const auto at = uint32_t(topicFile.data.size());
        const uint32_t size1 = 21 + uint32_t(layout.data.size());
        const uint32_t size = size1 + uint32_t(words.size());
        topicFile.u32(size).u32(unpacked).u32(~0u).u32(last ? ~0u : at + size).u32(size1).u8(type);
        topicFile.data.insert(topicFile.data.end(), layout.data.begin(), layout.data.end());
        topicFile.text(words);
    };
    const Bytes regions = Bytes{}.text(std::string(16, '\0')).u32(~0u).u32(~0u).u32(~0u);
    // A paragraph that counts as so many letters in topic offsets.
    const auto start = [](uint32_t letters) { return Bytes{}.u16(0).u8(letters * 2).u32(0).u16(0); };
    const auto window = [](Bytes layout, const std::string &told) {
        return layout.u8(0x86)
            .u8(5)
            .u16((uint32_t(6 + told.size() + 1) + 0x4000) * 2)
            .text(std::string(6, '\0') + told + '\0');
    };
    constexpr uint32_t kCows = 30; // the letters before the section
    record(2, regions, "Guide"s, 5);
    record(0x20, window(start(10), "VERMONT1, DBB001, `barn.bmp, 100'").u8(0x82).u8(0xff), "\0\0"s, 2);
    record(0x20, start(20).u8(0xe3).u32(kCowsHash).u8(0x89).u8(0x82).u8(0xff), "\0Of \x01\x03\0\0"s, 11);
    record(0x20, start(5).u8(0x82).u8(0xff), "COWS\0\0"s, 6);
    record(0x20,
           window(start(9), "VERMONT1, DBB001, `lost.bmp, 100'").u8(0xe3).u32(kNoteHash).u8(0x89).u8(0x82).u8(0xff),
           "\0\0Moo\0\0"s, 7);
    const uint32_t note = kCows + 5 + 9;
    record(2, regions, "Popup"s, 5);
    record(0x20, start(4).u8(0x82).u8(0xff), "Said\0\0"s, 6, true);

    // "Hay" and "cows": their letters packed, none of them a repeat.
    const Bytes phrases = Bytes{}.u16(2).u16(0x100).u32(7).u16(6).u16(9).u16(13).u8(0).text("Haycows");
    helpfile::Archive file;
    file.add("barn.bmp", Bytes{}
                             .text("BM")
                             .u32(62)
                             .u32(0)
                             .u32(54)
                             .u32(40)
                             .u32(1)
                             .u32(2)
                             .u16(1)
                             .u16(24)
                             .text(std::string(24, '\0'))
                             .u32(0x0000ff)
                             .u32(0xff0000));
    const auto keywords = [&](const std::string &level, const std::string &name, uint32_t offset) {
        file.add("|" + level + "KWBTREE", helpfile::oneLeafTree(1, Bytes{}.text(name + '\0').u16(1).u32(0)));
        file.add("|" + level + "KWDATA", Bytes{}.u32(offset));
    };
    keywords("0", "Moo", kCows + 5);
    keywords("1", "Guide", 0);
    keywords("2", "Cows", kCows);
    file.add("|CONTEXT", helpfile::oneLeafTree(2, Bytes{}.u32(kNoteHash).u32(note).u32(kCowsHash).u32(kCows)));
    file.add("|Phrases", phrases);
    file.add("|SYSTEM", Bytes{}.u16(0x036c).u16(27).u16(1).u32(0).u16(0));
    file.add("|TOPIC", topicFile);
    file.add("|TTLBTREE", helpfile::oneLeafTree(2, Bytes{}.u32(0).text("Guide\0"s).u32(note).text("Popup\0"s)));
    return file.finish();
}

/** One of Windows 3.1's whose text isn't compressed: two topics, a block each, the second the contents. */
inline std::vector<uint8_t> makePlainHelp() {
    using helpfile::Bytes;
    using namespace std::string_literals;
    constexpr uint32_t kBlock = 4096;
    constexpr uint32_t kSecondBlock = 0x4000; // a place in the second block starts from here
    constexpr uint32_t kFirst = 12;
    Bytes topicFile;
    const auto topic = [&](uint32_t place, const std::string &title, const Bytes &layout, const std::string &words,
                           bool last) {
        topicFile.u32(~0u).u32(place).u32(~0u);
        const Bytes regions = Bytes{}.text(std::string(16, '\0')).u32(~0u).u32(~0u).u32(~0u);
        const uint32_t size1 = 21 + uint32_t(regions.data.size());
        const uint32_t text = place + size1 + uint32_t(title.size());
        topicFile.u32(size1 + uint32_t(title.size())).u32(uint32_t(title.size())).u32(~0u).u32(text).u32(size1).u8(2);
        topicFile.data.insert(topicFile.data.end(), regions.data.begin(), regions.data.end());
        topicFile.text(title);
        const uint32_t size2 = 21 + uint32_t(layout.data.size());
        topicFile.u32(size2 + uint32_t(words.size())).u32(uint32_t(words.size())).u32(place);
        topicFile.u32(last ? ~0u : kSecondBlock + kFirst).u32(size2).u8(0x20);
        topicFile.data.insert(topicFile.data.end(), layout.data.begin(), layout.data.end());
        topicFile.text(words);
    };
    const auto start = [] { return Bytes{}.u16(0).u8(0).u32(0).u16(0); };
    // The same byte in the Symbol font and in another.
    topic(kFirst, "Farm", start().u8(0x80).u16(1).u8(0x80).u16(0).u8(0x82).u8(0xff), "now\0\xbe\0later, 1\xbe\0\0"s,
          false);
    topicFile.data.resize(kBlock);
    topic(kSecondBlock + kFirst, "Contents", start().u8(0x82).u8(0xff), "Here\0\0"s, true);

    helpfile::Archive file;
    const auto font = [](Bytes &to, uint32_t name) {
        to.text(std::string(3, '\0')).u8(name).text(std::string(7, '\0'));
    };
    Bytes fonts;
    fonts.u16(2).u16(2).u16(8).u16(8 + 2 * 8).text("Helv\0\0\0\0Symbol\0\0"s);
    font(fonts, 0);
    font(fonts, 1);
    file.add("|FONT", fonts);
    file.add("|SYSTEM",
             Bytes{}.u16(0x036c).u16(21).u16(1).u32(0).u16(0).u16(1).u16(5).text("Farm\0"s).u16(3).u16(4).u32(
                 kSecondBlock + kFirst));
    file.add("|TOPIC", topicFile);
    file.add("|TTLBTREE", helpfile::oneLeafTree(
                              2, Bytes{}.u32(kFirst).text("Farm\0"s).u32(kSecondBlock + kFirst).text("Contents\0"s)));
    return file.finish();
}

} // namespace reluva::test
