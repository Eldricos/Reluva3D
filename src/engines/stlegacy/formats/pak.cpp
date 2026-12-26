// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/formats/pak.h"

#include "common/bytes.h"
#include "common/text.h"

#include <cstring>
#include <string>
#include <utility>

namespace reluva::stlegacy {

Error Pak::read(std::vector<uint8_t> data) {
    _data = std::move(data);
    _entries.clear();
    // The program checks neither the magic nor any offset (0x62dd40).
    if (_data.size() < kPakHeaderSize || readLE32(_data.data()) != kPakMagic)
        return Error::fail("not a db.pak: no MDPK at its start");
    const uint64_t count = readLE32(_data.data() + 4);
    if (count * kPakEntrySize > _data.size() - kPakHeaderSize)
        return Error::fail("its " + std::to_string(count) + " entries run past the file's end");
    _base = kPakHeaderSize + size_t(count) * kPakEntrySize;
    const uint64_t rest = _data.size() - _base;
    _entries.resize(size_t(count));
    for (size_t i = 0; i < _entries.size(); ++i) {
        const uint8_t *p = _data.data() + kPakHeaderSize + i * kPakEntrySize;
        PakEntry &e = _entries[i];
        const auto *name = reinterpret_cast<const char *>(p);
        e.name.assign(name, strnlen(name, kPakNameSize));
        e.textOffset = readLE32(p + 100);
        e.textSize = readLE32(p + 104);
        const uint64_t recordOffset = readLE32(p + 108);
        const uint64_t recordCount = readLE32(p + 112);
        const uint64_t includeCount = readLE32(p + 116);
        const std::string which = "entry " + std::to_string(i) + " (" + e.name + ")";
        if (e.textSize == 0 || uint64_t(e.textOffset) + e.textSize > rest ||
            _data[_base + e.textOffset + e.textSize - 1])
            return Error::fail(which + ": its text runs past the file's end, or doesn't end in a NUL");
        // Each entry's includes follow its records (0x62d2ec).
        if (recordOffset + recordCount * kPakRecordSize + includeCount * 4 > rest)
            return Error::fail(which + ": its records or includes run past the file's end");
        const uint8_t *r = _data.data() + _base + recordOffset;
        e.records.resize(size_t(recordCount));
        for (PakRecord &rec : e.records) {
            rec.owner = readLE32(r);
            rec.keyOffset = readLE32(r + 4);
            rec.valueOffset = readLE32(r + 8);
            r += kPakRecordSize;
        }
        e.includes.resize(size_t(includeCount));
        for (uint32_t &inc : e.includes) {
            inc = readLE32(r);
            r += 4;
            if (inc >= count)
                return Error::fail(which + ": an include of entry " + std::to_string(inc) + ", which isn't one");
        }
    }
    // Owners are checked once every entry's text is known.
    for (size_t i = 0; i < _entries.size(); ++i)
        for (const PakRecord &rec : _entries[i].records) {
            const std::string which = "entry " + std::to_string(i) + " (" + _entries[i].name + ")";
            if (rec.owner >= count)
                return Error::fail(which + ": a record owned by entry " + std::to_string(rec.owner) +
                                   ", which isn't one");
            const PakEntry &owner = _entries[rec.owner];
            if (rec.keyOffset >= owner.textSize || rec.valueOffset >= owner.textSize)
                return Error::fail(which + ": a record past its owner's text");
        }
    return Error::success();
}

int Pak::find(std::string_view name) const {
    for (size_t i = 0; i < _entries.size(); ++i)
        if (text::equalsIgnoreCase(_entries[i].name, name))
            return int(i);
    return -1;
}

std::string_view Pak::text(const PakEntry &entry) const {
    return {reinterpret_cast<const char *>(_data.data() + _base + entry.textOffset), entry.textSize - 1};
}

// Every text ends in a NUL (read() checks), so a string from inside one ends there at the latest.
std::string_view Pak::stringAt(uint32_t owner, uint32_t offset) const {
    const PakEntry &e = _entries[owner];
    const auto *start = reinterpret_cast<const char *>(_data.data() + _base + e.textOffset + offset);
    return {start, strnlen(start, e.textSize - offset)};
}

std::string_view Pak::key(const PakRecord &record) const {
    return stringAt(record.owner, record.keyOffset);
}

std::string_view Pak::value(const PakRecord &record) const {
    return stringAt(record.owner, record.valueOffset);
}

} // namespace reluva::stlegacy
