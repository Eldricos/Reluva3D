// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/mpq.h"

#include "common/bytes.h"
#include "common/dcl.h"
#include "common/mpq_sound.h"

#include <algorithm>
#include <array>
#include <bit>
#include <fstream>
#include <set>
#include <span>
#include <sstream>

namespace reluva {

namespace {

constexpr uint32_t kMagic = tagLE('M', 'P', 'Q', '\x1a');
constexpr uint32_t kHeaderSize = 32;
constexpr uint32_t kHeaderStep = 512;
constexpr uint32_t kRecordSize = 16;

constexpr uint32_t kNeverUsed = 0xffffffff;

constexpr uint32_t kImploded = 0x100;
constexpr uint32_t kCompressed = 0x200;
constexpr uint32_t kEncrypted = 0x10000;
constexpr uint32_t kKeyByPlace = 0x20000;
constexpr uint32_t kExists = 0x80000000;
constexpr uint32_t kKnownFlags = kImploded | kCompressed | kEncrypted | kKeyByPlace | kExists;

/** What a name is hashed for: each has its own part of the table of numbers. */
enum class HashKind { kSlot = 0, kNameA = 1, kNameB = 2, kKey = 3 };
constexpr size_t kDecryptPart = 4;

/** The format's five tables of 256 numbers, end to end. */
const std::array<uint32_t, 5 * 256> &numbers() {
    static const std::array<uint32_t, 5 * 256> kNumbers = [] {
        std::array<uint32_t, 5 * 256> table{};
        uint32_t seed = 0x100001;
        const auto next = [&] {
            seed = (seed * 125 + 3) % 0x2aaaab;
            return seed & 0xffff;
        };
        for (size_t i = 0; i < 256; ++i)
            for (size_t part = 0; part < 5; ++part) {
                const uint32_t high = next();
                table[part * 256 + i] = high << 16 | next();
            }
        return table;
    }();
    return kNumbers;
}

uint32_t hashName(std::string_view name, HashKind kind) {
    uint32_t a = 0x7fed7fed;
    uint32_t b = 0xeeeeeeee;
    for (const char ch : name) {
        uint32_t c = uint8_t(ch);
        if (c >= 'a' && c <= 'z')
            c -= 'a' - 'A';
        else if (c == '/')
            c = '\\';
        a = numbers()[size_t(kind) * 256 + c] ^ (a + b);
        b = c + a + b * 33 + 3;
    }
    return a;
}

/** Decrypts the whole 32-bit words of `data`; bytes left over aren't encrypted. */
void decrypt(std::span<uint8_t> data, uint32_t key) {
    uint32_t running = 0xeeeeeeee;
    for (size_t at = 0; at + 4 <= data.size(); at += 4) {
        running += numbers()[kDecryptPart * 256 + (key & 0xff)];
        const uint32_t value = readLE32(&data[at]) ^ (key + running);
        writeLE32(&data[at], value);
        key = ((~key << 21) + 0x11111111) | key >> 11;
        running = value + running * 33 + 3;
    }
}

bool readAt(std::istream &in, uint64_t offset, std::span<uint8_t> out) {
    in.clear();
    in.seekg(std::streamoff(offset));
    in.read(reinterpret_cast<char *>(out.data()), std::streamsize(out.size()));
    return size_t(in.gcount()) == out.size();
}

/** Unpacks one sector whose first byte says how it's packed, adding `size` bytes to `out`. */
bool unpackSector(std::span<const uint8_t> data, size_t size, std::vector<uint8_t> &out) {
    constexpr uint8_t kHuffman = 0x01;
    constexpr uint8_t kImplode = 0x08;
    constexpr uint8_t kAdpcmMono = 0x40;
    constexpr uint8_t kAdpcmStereo = 0x80;
    if (data.empty())
        return false;
    uint8_t packing = data[0];
    data = data.subspan(1);
    if (packing == kImplode)
        return decompressDCL(data.data(), uint32_t(data.size()), out, out.size() + size);
    std::vector<uint8_t> codes;
    if (packing & kHuffman) {
        if (!unpackMpqHuffman(data, size, codes))
            return false;
        data = codes;
        packing = uint8_t(packing & ~kHuffman);
        if (packing == 0) {
            out.insert(out.end(), codes.begin(), codes.end());
            return true;
        }
    }
    if (packing != kAdpcmMono && packing != kAdpcmStereo)
        return false;
    return unpackMpqAdpcm(data, packing == kAdpcmMono ? 1 : 2, size, out);
}

} // namespace

Error MpqArchive::open(const std::filesystem::path &path) {
    *this = {};
    _path = path;
    std::ifstream in(path, std::ios::binary);
    std::error_code ec;
    const uint64_t fileSize = std::filesystem::file_size(path, ec);
    if (!in || ec)
        return Error::fail("Couldn't read " + path.string());
    std::vector<uint8_t> part(size_t{1} << 20);
    bool found = false;
    for (uint64_t at = 0; at < fileSize && !found; at += part.size()) {
        const size_t size = size_t(std::min<uint64_t>(part.size(), fileSize - at));
        if (!readAt(in, at, std::span(part).first(size)))
            return Error::fail("Couldn't read " + path.string());
        for (size_t i = 0; i + kHeaderSize <= size && !found; i += kHeaderStep)
            if (readLE32(&part[i]) == kMagic) {
                _start = at + i;
                found = true;
            }
    }
    const std::string name = path.filename().string();
    if (!found)
        return Error::fail(name + " isn't an MPQ archive");
    if (Error err = readTables(in, fileSize))
        return Error::fail(name + ": " + err.message);

    // StarCraft's patch has its list only in Portuguese.
    std::vector<uint8_t> list;
    const std::vector<uint16_t> listLanguages = languages("(listfile)");
    _language = listLanguages.empty() ? uint16_t{0} : listLanguages[0];
    const bool listed = !listLanguages.empty() && !read("(listfile)", list);
    _language = 0;
    if (listed) {
        std::istringstream lines(std::string(list.begin(), list.end()));
        std::vector<std::string> names = {"(listfile)"};
        for (std::string line; std::getline(lines, line);) {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            names.push_back(line);
        }
        addNames(names);
    }
    return Error::success();
}

Error MpqArchive::readTables(std::istream &in, uint64_t fileSize) {
    std::array<uint8_t, kHeaderSize> header{};
    if (!readAt(in, _start, header))
        return Error::fail("its header is cut short");
    if (readLE32(&header[4]) != kHeaderSize || readLE16(&header[12]) != 0)
        return Error::fail("it's of a later version of the format, which isn't read");
    const unsigned sectorShift = readLE16(&header[14]);
    const uint64_t slotsAt = _start + readLE32(&header[16]);
    const uint64_t blocksAt = _start + readLE32(&header[20]);
    const uint32_t slotCount = readLE32(&header[24]);
    const uint32_t blockCount = readLE32(&header[28]);
    if (sectorShift > 15 || !std::has_single_bit(slotCount) || slotsAt + uint64_t(slotCount) * kRecordSize > fileSize ||
        blocksAt + uint64_t(blockCount) * kRecordSize > fileSize)
        return Error::fail("its header is damaged");
    _sectorSize = 512u << sectorShift;

    std::vector<uint8_t> table(size_t(slotCount) * kRecordSize);
    if (!readAt(in, slotsAt, table))
        return Error::fail("its table of names is cut short");
    decrypt(table, hashName("(hash table)", HashKind::kKey));
    for (size_t at = 0; at < table.size(); at += kRecordSize)
        _slots.push_back(
            {readLE32(&table[at]), readLE32(&table[at + 4]), readLE16(&table[at + 8]), readLE32(&table[at + 12])});

    table.resize(size_t(blockCount) * kRecordSize);
    if (!readAt(in, blocksAt, table))
        return Error::fail("its table of files is cut short");
    decrypt(table, hashName("(block table)", HashKind::kKey));
    for (size_t at = 0; at < table.size(); at += kRecordSize)
        _blocks.push_back(
            {readLE32(&table[at]), readLE32(&table[at + 4]), readLE32(&table[at + 8]), readLE32(&table[at + 12])});
    return Error::success();
}

void MpqArchive::addNames(const std::vector<std::string> &names) {
    for (const std::string &name : names)
        if (!name.empty() && !slots(name).empty()) {
            std::string shown = name;
            std::ranges::replace(shown, '\\', '/');
            _names.try_emplace(normalizeArchiveName(name), shown);
        }
}

std::vector<const MpqArchive::Slot *> MpqArchive::slots(std::string_view name) const {
    std::vector<const Slot *> found;
    if (_slots.empty())
        return found;
    const uint32_t nameA = hashName(name, HashKind::kNameA);
    const uint32_t nameB = hashName(name, HashKind::kNameB);
    size_t at = hashName(name, HashKind::kSlot) & (_slots.size() - 1);
    for (size_t i = 0; i < _slots.size(); ++i, at = (at + 1) & (_slots.size() - 1)) {
        const Slot &slot = _slots[at];
        if (slot.block == kNeverUsed)
            break;
        if (slot.nameA == nameA && slot.nameB == nameB && slot.block < _blocks.size() &&
            (_blocks[slot.block].flags & kExists))
            found.push_back(&slot);
    }
    return found;
}

const MpqArchive::Block *MpqArchive::find(std::string_view name) const {
    const Block *neutral = nullptr;
    for (const Slot *slot : slots(name)) {
        if (slot->language == _language)
            return &_blocks[slot->block];
        if (slot->language == 0)
            neutral = &_blocks[slot->block];
    }
    return neutral;
}

std::vector<uint16_t> MpqArchive::languages(std::string_view name) const {
    std::vector<uint16_t> out;
    for (const Slot *slot : slots(name))
        out.push_back(slot->language);
    std::ranges::stable_sort(out);
    return out;
}

std::vector<std::string> MpqArchive::list() const {
    std::vector<std::string> out;
    for (const auto &[key, name] : _names)
        out.push_back(name);
    return out;
}

bool MpqArchive::stat(std::string_view name, Entry &out) const {
    const Block *block = find(name);
    if (!block)
        return false;
    out = {block->size, block->packedSize, (block->flags & kEncrypted) != 0};
    return true;
}

size_t MpqArchive::fileCount() const {
    std::set<uint32_t> used;
    for (const Slot &slot : _slots)
        if (slot.block < _blocks.size() && (_blocks[slot.block].flags & kExists))
            used.insert(slot.block);
    return used.size();
}

Error MpqArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    out.clear();
    const auto fail = [&](const std::string &why) {
        out.clear();
        return Error::fail(std::string(name) + " in " + _path.filename().string() + " " + why);
    };
    const Block *block = find(name);
    if (!block)
        return fail("isn't there");
    if (block->flags & ~kKnownFlags)
        return fail("is kept in a way that isn't read");
    std::error_code ec;
    const uint64_t fileSize = std::filesystem::file_size(_path, ec);
    const uint64_t offset = _start + block->offset;
    if (ec || offset + block->packedSize > fileSize)
        return fail("is cut short");
    std::ifstream in(_path, std::ios::binary);
    std::vector<uint8_t> data(block->packedSize);
    if (!in || !readAt(in, offset, data))
        return fail("couldn't be read");

    const bool encrypted = (block->flags & kEncrypted) != 0;
    uint32_t key = 0;
    if (encrypted) {
        const size_t folder = name.find_last_of("\\/");
        key = hashName(folder == std::string_view::npos ? name : name.substr(folder + 1), HashKind::kKey);
        if (block->flags & kKeyByPlace)
            key = (key + block->offset) ^ block->size;
    }
    const uint32_t sectors = block->size / _sectorSize + (block->size % _sectorSize != 0);

    if (!(block->flags & (kImploded | kCompressed))) {
        if (data.size() < block->size)
            return fail("is cut short");
        data.resize(block->size);
        if (encrypted)
            for (uint32_t i = 0; i < sectors; ++i) {
                const size_t at = size_t(i) * _sectorSize;
                decrypt(std::span(data).subspan(at, std::min<size_t>(_sectorSize, data.size() - at)), key + i);
            }
        out = std::move(data);
        return Error::success();
    }

    const size_t places = (size_t(sectors) + 1) * 4;
    if (data.size() < places)
        return fail("is cut short");
    if (encrypted)
        decrypt(std::span(data).first(places), key - 1);
    for (uint32_t i = 0; i < sectors; ++i) {
        const uint32_t from = readLE32(&data[size_t(i) * 4]);
        const uint32_t to = readLE32(&data[size_t(i) * 4 + 4]);
        const size_t before = out.size();
        const size_t size = std::min<size_t>(_sectorSize, block->size - before);
        if (from < places || to < from || to > data.size())
            return fail("is damaged");
        const std::span<uint8_t> sector = std::span(data).subspan(from, to - from);
        if (encrypted)
            decrypt(sector, key + i);
        // One that packing didn't make smaller is kept as it is.
        bool whole = true;
        if (sector.size() == size)
            out.insert(out.end(), sector.begin(), sector.end());
        else if (block->flags & kCompressed)
            whole = unpackSector(sector, size, out);
        else
            whole = decompressDCL(sector.data(), uint32_t(sector.size()), out, before + size);
        if (!whole || out.size() != before + size)
            return fail("is damaged, or packed in a way that isn't read");
    }
    return Error::success();
}

} // namespace reluva
