// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/formats/media_db.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "common/stream.h"

namespace reluva::ishell {

namespace {

constexpr size_t kTables = 0x0a;
constexpr size_t kDirectory = 0x0c;
constexpr size_t kDirectoryEntry = 18;
constexpr uint16_t kNames = 7;
constexpr uint16_t kPlaces = 9;
constexpr size_t kNameSize = 21;
constexpr size_t kNameRecord = 25;
constexpr size_t kPlaceRecord = 11;

struct Table {
    size_t offset = 0;
    size_t count = 0;
};

// The index's count of records is 0 for some tables, so it's taken from the size.
bool findTable(const std::vector<uint8_t> &index, uint16_t id, size_t record, Table &out) {
    if (index.size() < kDirectory)
        return false;
    const size_t tables = readBE16(index.data() + kTables);
    for (size_t n = 0; n < tables && kDirectory + (n + 1) * kDirectoryEntry <= index.size(); n++) {
        const uint8_t *p = index.data() + kDirectory + n * kDirectoryEntry;
        if (readBE16(p) != id)
            continue;
        out.offset = readBE32(p + 2);
        const size_t size = readBE32(p + 6);
        out.count = size / record;
        return out.offset <= index.size() && size <= index.size() - out.offset;
    }
    return false;
}

} // namespace

Error MediaDb::open(const std::filesystem::path &folder) {
    std::vector<uint8_t> index;
    std::vector<uint8_t> data;
    const auto indexFile = fs::findFile(folder, "MEDIADB.IN1");
    const auto dataFile = fs::findFile(folder, "MEDIADB.DBB");
    if (!indexFile || !dataFile || !readFile(*indexFile, index) || !readFile(*dataFile, data))
        return Error::fail("MEDIADB can't be read in " + folder.string());
    return parse(index, std::move(data));
}

Error MediaDb::parse(const std::vector<uint8_t> &index, std::vector<uint8_t> data) {
    _entries.clear();
    Table names;
    Table places;
    if (!findTable(index, kNames, kNameRecord, names) || !findTable(index, kPlaces, kPlaceRecord, places))
        return Error::fail("MEDIADB.IN1: no table of names");
    for (size_t n = 0; n < names.count; n++) {
        const uint8_t *p = index.data() + names.offset + n * kNameRecord;
        Entry entry;
        for (size_t i = 0; i < kNameSize && p[i]; i++)
            entry.name += char(p[i]);
        entry.name.erase(0, entry.name.rfind('/') + 1);
        const size_t first = readBE16(p + kNameSize);
        const size_t copies = readBE16(p + kNameSize + 2);
        if (!copies)
            continue;
        if (first < 1 || first > places.count)
            return Error::fail("MEDIADB.IN1: " + entry.name + " is in no place");
        const uint8_t *place = index.data() + places.offset + (first - 1) * kPlaceRecord;
        entry.offset = readBE32(place + 2);
        entry.size = readBE32(place + 6);
        if (entry.offset > data.size() || entry.size > data.size() - entry.offset)
            return Error::fail("MEDIADB.DBB: " + entry.name + " is cut short");
        _entries.push_back(entry);
    }
    _data = std::move(data);
    return Error::success();
}

bool MediaDb::read(const std::string &name, std::string &out) const {
    const std::string wanted = fs::toLower(name);
    for (const Entry &entry : _entries)
        if (fs::toLower(entry.name) == wanted) {
            out.assign(reinterpret_cast<const char *>(_data.data()) + entry.offset, entry.size);
            return true;
        }
    return false;
}

} // namespace reluva::ishell
