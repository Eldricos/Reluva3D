// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/simant/database.h"

#include "common/bytes.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <map>

namespace reluva::simant {

namespace {

// The index: a count, then nothing to the 20th byte; each entry its
// record's place in the records, its id, its kind and its flags (7:86d2).
constexpr size_t kIndexHeader = 20;
constexpr size_t kIndexEntry = 8;
// The records: a mark, the count, the bytes after this header, 4 of 0.
// Each record: the mark, 2 bytes of 0, its length, its bytes.
constexpr size_t kDataHeader = 14;
constexpr size_t kRecordHeader = 10;
constexpr uint32_t kMark = 0x12345678;
constexpr uint8_t kPacked = 1; // tested at 7:87a2

// Okumura's LZSS, as the game unpacks it (7:a62a, 7:a668): a ring of
// 4096 bytes of spaces, written from 0xfee; each flag byte from its
// lowest bit, 1 a byte as it is, 0 a place in the ring and a length.
constexpr size_t kRing = 4096;
constexpr size_t kRingStart = 0xfee;
constexpr size_t kShortest = 3;

Error unpack(const uint8_t *in, size_t size, std::vector<uint8_t> &out) {
    if (size < 2)
        return Error::fail("a packed record without its size");
    const size_t wanted = readLE16(in);
    std::array<uint8_t, kRing> ring{};
    ring.fill(' ');
    size_t r = kRingStart;
    size_t at = 2;
    out.clear();
    out.reserve(wanted);
    while (out.size() < wanted) {
        if (at >= size)
            return Error::fail("a packed record cut short");
        uint8_t flags = in[at++];
        for (int bit = 0; bit < 8 && out.size() < wanted; ++bit, flags >>= 1) {
            if (flags & 1) {
                if (at >= size)
                    return Error::fail("a packed record cut short");
                out.push_back(in[at]);
                ring[r] = in[at++];
                r = (r + 1) % kRing;
                continue;
            }
            if (at + 2 > size)
                return Error::fail("a packed record cut short");
            const size_t from = in[at] | (size_t(in[at + 1] & 0xf0) << 4);
            const size_t length = (in[at + 1] & 0xf) + kShortest;
            at += 2;
            for (size_t i = 0; i < length && out.size() < wanted; ++i) {
                const uint8_t c = ring[(from + i) % kRing];
                out.push_back(c);
                ring[r] = c;
                r = (r + 1) % kRing;
            }
        }
    }
    return Error::success();
}

// Packed again as bytes as they are, which the game unpacks as it does
// its own: longer than its own packing, but never wrong.
void pack(const std::vector<uint8_t> &data, std::vector<uint8_t> &out) {
    out.resize(2);
    writeLE16(out.data(), uint16_t(data.size()));
    for (size_t i = 0; i < data.size(); i += 8) {
        const size_t n = std::min<size_t>(8, data.size() - i);
        out.push_back(uint8_t((1u << n) - 1));
        out.insert(out.end(), data.begin() + std::ptrdiff_t(i), data.begin() + std::ptrdiff_t(i + n));
    }
}

void put32(std::vector<uint8_t> &out, uint32_t v) {
    const size_t at = out.size();
    out.resize(at + 4);
    writeLE32(out.data() + at, v);
}

void put16(std::vector<uint8_t> &out, uint16_t v) {
    const size_t at = out.size();
    out.resize(at + 2);
    writeLE16(out.data() + at, v);
}

} // namespace

Error readDatabase(const std::vector<uint8_t> &index, const std::vector<uint8_t> &data,
                   std::vector<DatabaseRecord> &out) {
    out.clear();
    if (index.size() < kIndexHeader || data.size() < kDataHeader || readLE32(data.data()) != kMark)
        return Error::fail("not one of SimAnt's databases");
    const size_t count = readLE16(index.data());
    if (index.size() < kIndexHeader + count * kIndexEntry)
        return Error::fail("an index cut short");
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *entry = index.data() + kIndexHeader + i * kIndexEntry;
        DatabaseRecord record;
        record.id = readLE16(entry + 4);
        record.kind = entry[6];
        record.flags = entry[7];
        const size_t at = kDataHeader + size_t(readLE32(entry));
        if (at + kRecordHeader > data.size() || readLE32(data.data() + at) != kMark)
            return Error::fail(text::format("record %u isn't where its index says", unsigned(record.id)));
        const size_t length = readLE32(data.data() + at + 6);
        if (length > data.size() - at - kRecordHeader)
            return Error::fail(text::format("record %u cut short", unsigned(record.id)));
        const uint8_t *body = data.data() + at + kRecordHeader;
        if (record.flags & kPacked) {
            if (Error e = unpack(body, length, record.data))
                return Error::fail(text::format("record %u: %s", unsigned(record.id), e.message.c_str()));
        } else {
            record.data.assign(body, body + length);
        }
        out.push_back(std::move(record));
    }
    return Error::success();
}

void writeDatabase(const std::vector<DatabaseRecord> &records, std::vector<uint8_t> &index,
                   std::vector<uint8_t> &data) {
    index.assign(kIndexHeader, 0);
    writeLE16(index.data(), uint16_t(records.size()));
    data.assign(kDataHeader, 0);
    writeLE32(data.data(), kMark);
    writeLE16(data.data() + 4, uint16_t(records.size()));
    std::vector<uint8_t> body;
    for (const DatabaseRecord &record : records) {
        put32(index, uint32_t(data.size() - kDataHeader));
        put16(index, record.id);
        index.push_back(record.kind);
        index.push_back(record.flags);
        if (record.flags & kPacked)
            pack(record.data, body);
        else
            body = record.data;
        put32(data, kMark);
        put16(data, 0);
        put32(data, uint32_t(body.size()));
        data.insert(data.end(), body.begin(), body.end());
    }
    writeLE32(data.data() + 6, uint32_t(data.size() - kDataHeader));
}

Error readStringList(const std::vector<uint8_t> &record, std::vector<std::string> &out) {
    out.clear();
    if (record.size() < 2)
        return Error::fail("a list of strings without its count");
    const size_t count = readBE16(record.data());
    size_t at = 2;
    for (size_t i = 0; i < count; ++i) {
        if (at >= record.size() || at + 1 + record[at] > record.size())
            return Error::fail("a list of strings cut short");
        out.emplace_back(record.begin() + std::ptrdiff_t(at + 1), record.begin() + std::ptrdiff_t(at + 1 + record[at]));
        at += 1 + record[at];
    }
    return Error::success();
}

Error writeStringList(const std::vector<uint8_t> &record, const std::vector<std::string> &strings,
                      std::vector<uint8_t> &out) {
    std::vector<std::string> own;
    if (Error e = readStringList(record, own))
        return e;
    if (own.size() != strings.size())
        return Error::fail("not as many strings as the list's");
    size_t end = 2;
    for (const std::string &s : own)
        end += 1 + s.size();
    out.assign(record.begin(), record.begin() + 2);
    for (const std::string &s : strings) {
        if (s.size() > 255)
            return Error::fail("a string longer than 255 bytes: " + s.substr(0, 40));
        out.push_back(uint8_t(s.size()));
        out.insert(out.end(), s.begin(), s.end());
    }
    out.insert(out.end(), record.begin() + std::ptrdiff_t(end), record.end());
    return Error::success();
}

std::string readText(const std::vector<uint8_t> &record) {
    std::string words(record.begin(), record.end());
    return words.substr(0, words.find('\0'));
}

std::vector<uint8_t> writeText(const std::vector<uint8_t> &record, const std::string &words) {
    std::vector<uint8_t> out(words.begin(), words.end());
    size_t end = 0;
    while (end < record.size() && record[end] != 0)
        ++end;
    out.insert(out.end(), record.begin() + std::ptrdiff_t(end), record.end());
    if (end == record.size())
        out.push_back(0);
    return out;
}

namespace {

// The menus: a list of 4-byte places, ended by a 0, of lists of the
// places of their words, then the words, each ended by a 0. `entries`
// is where in the table each word's place is; `strings`, where each word
// starts, in order; `tableEnd`, where the first does.
struct MenuTable {
    size_t tableEnd = 0;
    std::vector<size_t> entries;
    std::vector<size_t> strings;
};

Error menuTable(const std::vector<uint8_t> &record, MenuTable &table) {
    const auto list = [&](size_t at, std::vector<size_t> &out) {
        for (;; at += 4) {
            if (at + 4 > record.size())
                return false;
            const size_t v = readLE32(record.data() + at);
            if (v == 0)
                return true;
            out.push_back(at);
        }
    };
    std::vector<size_t> menus;
    if (!list(0, menus))
        return Error::fail("menus without their table");
    table = {};
    table.tableEnd = record.size();
    for (size_t menu : menus) {
        const size_t at = readLE32(record.data() + menu);
        if (!list(at, table.entries))
            return Error::fail("a menu's list cut short");
    }
    for (size_t entry : table.entries)
        table.tableEnd = std::min<size_t>(table.tableEnd, readLE32(record.data() + entry));
    for (size_t menu : menus)
        if (readLE32(record.data() + menu) >= table.tableEnd)
            return Error::fail("a menu's list among the words");
    for (size_t at = table.tableEnd; at < record.size();) {
        table.strings.push_back(at);
        while (at < record.size() && record[at] != 0)
            ++at;
        if (at == record.size())
            return Error::fail("a menu's words without their end");
        ++at;
    }
    for (size_t entry : table.entries)
        if (!std::binary_search(table.strings.begin(), table.strings.end(), size_t(readLE32(record.data() + entry))))
            return Error::fail("a menu's table that doesn't lead to its words");
    return Error::success();
}

} // namespace

Error readMenus(const std::vector<uint8_t> &record, std::vector<std::string> &out) {
    MenuTable table;
    if (Error e = menuTable(record, table))
        return e;
    out.clear();
    for (size_t at : table.strings)
        out.emplace_back(reinterpret_cast<const char *>(record.data() + at));
    return Error::success();
}

Error writeMenus(const std::vector<uint8_t> &record, const std::vector<std::string> &items, std::vector<uint8_t> &out) {
    MenuTable table;
    if (Error e = menuTable(record, table))
        return e;
    if (items.size() != table.strings.size())
        return Error::fail("not as many menu items as the game's");
    out.assign(record.begin(), record.begin() + std::ptrdiff_t(table.tableEnd));
    std::map<size_t, size_t> moved;
    for (size_t i = 0; i < items.size(); ++i) {
        moved[table.strings[i]] = out.size();
        out.insert(out.end(), items[i].begin(), items[i].end());
        out.push_back(0);
    }
    for (size_t entry : table.entries)
        writeLE32(out.data() + entry, uint32_t(moved.at(readLE32(record.data() + entry))));
    return Error::success();
}

} // namespace reluva::simant
