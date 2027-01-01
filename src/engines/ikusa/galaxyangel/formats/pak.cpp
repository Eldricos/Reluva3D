// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/formats/pak.h"

#include "common/bytes.h"
#include "common/code_page.h"
#include "common/stream.h"
#include "common/text.h"
#include "common/zip.h"

#include <algorithm>
#include <fstream>
#include <string>

namespace reluva::ikusa::galaxyangel {

namespace {

constexpr size_t kHeaderBytes = 8;
constexpr size_t kEntryBytes = 12;
constexpr size_t kPackedHeaderBytes = 10; // "Z0", the size and the CRC-32
// Far over the largest entry, a sound of 7 MB: a damaged size asks for no more.
constexpr uint32_t kLargestEntry = 64u << 20;

} // namespace

uint32_t nameHash(std::string_view name) {
    uint32_t sum = 0;
    uint32_t rest = 0;
    for (const char letter : name) {
        const uint32_t value = uint32_t(int32_t(int8_t(letter)));
        sum += value;
        rest = rest * 256 + value;
        if (rest & 0xff800000u)
            rest %= 0xfff9d7u;
    }
    return (sum & 0xff) << 24 | rest;
}

uint32_t entryId(std::string_view name) {
    return nameHash(text::toLower(text::CodePage::kJapanese, name));
}

bool isPacked(const std::vector<uint8_t> &stored) {
    return stored.size() >= kPackedHeaderBytes && stored[0] == 'Z' && stored[1] == '0';
}

Error unpack(const std::vector<uint8_t> &stored, const std::string &what, std::vector<uint8_t> &out) {
    out.clear();
    if (!isPacked(stored))
        return Error::fail(what + " isn't packed as the game's files are");
    const uint32_t size = readBE32(stored.data() + 2);
    if (size > kLargestEntry)
        return Error::fail(what + " is too large");
    if (Error e = inflateRaw(stored.data() + kPackedHeaderBytes, stored.size() - kPackedHeaderBytes, size, out))
        return Error::fail(what + ": " + e.message);
    if (crc32(out.data(), out.size()) != readBE32(stored.data() + 6)) {
        out.clear();
        return Error::fail(what + " is damaged");
    }
    return Error::success();
}

std::vector<uint8_t> pack(const std::vector<uint8_t> &data) {
    constexpr size_t kLargestBlock = 0xffff;
    std::vector<uint8_t> out = {'Z', '0'};
    const uint32_t size = uint32_t(data.size());
    const uint32_t sum = crc32(data.data(), data.size());
    const auto put = [&out](uint32_t value, int bytes) {
        for (; bytes > 0; --bytes, value >>= 8)
            out.push_back(uint8_t(value));
    };
    out.resize(kPackedHeaderBytes);
    writeBE32(out.data() + 2, size);
    writeBE32(out.data() + 6, sum);
    size_t at = 0;
    do {
        const size_t block = std::min(data.size() - at, kLargestBlock);
        put(at + block == data.size(), 1); // stored, and whether it's the last
        put(uint32_t(block), 2);
        put(~uint32_t(block), 2);
        out.insert(out.end(), data.begin() + ptrdiff_t(at), data.begin() + ptrdiff_t(at + block));
        at += block;
    } while (at < data.size());
    // As gzip ends. The game's zlib 1.1.3 needs a byte after the stream to find its end.
    put(sum, 4);
    put(size, 4);
    return out;
}

Error Pak::open(const std::filesystem::path &index) {
    _index = index;
    _entries.clear();
    std::vector<uint8_t> data;
    const std::string name = index.filename().string();
    if (!readFile(index, data))
        return Error::fail("can't read " + name);
    if (data.size() < kHeaderBytes || readLE32(data.data()) != tagLE('I', 'P', 'F', ' '))
        return Error::fail(name + " isn't one of the game's archives");
    const size_t count = readLE32(data.data() + 4);
    if (count > (data.size() - kHeaderBytes) / kEntryBytes)
        return Error::fail(name + " is cut short");
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *p = data.data() + kHeaderBytes + i * kEntryBytes;
        const uint32_t place = readLE32(p + 4);
        _entries.push_back({readLE32(p), place >> 28, place & 0x0fffffff, readLE32(p + 8)});
        if (i && _entries[i - 1].id >= _entries[i].id)
            return Error::fail(name + ": its entries are out of order");
    }
    return Error::success();
}

const Pak::Entry *Pak::find(uint32_t id) const {
    const auto it = std::lower_bound(_entries.begin(), _entries.end(), id,
                                     [](const Entry &entry, uint32_t wanted) { return entry.id < wanted; });
    return it != _entries.end() && it->id == id ? &*it : nullptr;
}

Error Pak::read(const Entry &entry, std::vector<uint8_t> &out) const {
    out.clear();
    std::filesystem::path volume = _index;
    volume.replace_extension(text::format(".p%02u", entry.volume));
    const std::string where = text::format("entry %08x of ", entry.id) + volume.filename().string();
    if (entry.size > kLargestEntry)
        return Error::fail(where + " is too large");
    std::ifstream in(volume, std::ios::binary);
    if (!in)
        return Error::fail("can't open " + volume.filename().string());
    std::vector<uint8_t> stored(entry.size);
    in.seekg(entry.offset);
    in.read(reinterpret_cast<char *>(stored.data()), std::streamsize(stored.size()));
    if (size_t(in.gcount()) != stored.size())
        return Error::fail(where + " is cut short");
    if (isPacked(stored))
        return unpack(stored, where, out);
    out = std::move(stored);
    return Error::success();
}

} // namespace reluva::ikusa::galaxyangel
