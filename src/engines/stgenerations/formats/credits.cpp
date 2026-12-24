// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stgenerations/formats/credits.h"

#include <algorithm>
#include <cstring>

namespace reluva::stgenerations {

namespace {

// The table's address (0x5401CC) and how many records are looked at, at most.
constexpr uint32_t kTable = 0x5401CC;
constexpr int kMostRecords = 1000;
constexpr size_t kMostBytes = 200;
// The section writeCredits adds.
constexpr char kSection[8] = {'.', 'r', 'e', 'l', 'u', 'v', 'a', 0};

// The program's headers, as far as the credits need them.
class Program {
public:
    explicit Program(const std::vector<uint8_t> &data) : _data(data) {
        _pe = u32(0x3C);
        if (u32(_pe) != 0x4550)
            return;
        _sections = u16(_pe + 6);
        _optional = _pe + 24;
        _base = u32(_optional + 28);
        _table = _optional + u16(_pe + 20);
        _valid = _table + 40 * (size_t)_sections <= _data.size();
    }

    bool valid() const { return _valid; }
    uint32_t u16(size_t o) const {
        return o + 2 <= _data.size() ? (uint32_t)_data[o] | (uint32_t)_data[o + 1] << 8 : 0u;
    }
    uint32_t u32(size_t o) const { return o + 4 <= _data.size() ? u16(o) | u16(o + 2) << 16 : 0u; }
    uint32_t sections() const { return _sections; }
    size_t pe() const { return _pe; }
    size_t optional() const { return _optional; }
    size_t table() const { return _table; }
    uint32_t base() const { return _base; }

    // A virtual address to a file offset, or 0.
    size_t offset(uint32_t va) const {
        for (uint32_t i = 0; i < _sections; i++) {
            size_t s = _table + 40 * i;
            uint32_t start = _base + u32(s + 12);
            uint32_t size = std::max(u32(s + 8), u32(s + 16));
            uint32_t raw = u32(s + 20);
            if (va >= start && va - start < size && raw + (va - start) < _data.size())
                return raw + (va - start);
        }
        return 0;
    }
    bool hasSection(const char (&name)[8]) const {
        for (uint32_t i = 0; i < _sections; i++)
            if (std::memcmp(_data.data() + _table + 40 * i, name, 8) == 0)
                return true;
        return false;
    }
    // The string at `va`, empty for 0; false if it isn't in the program.
    bool text(uint32_t va, std::string &out) const {
        size_t o = va ? offset(va) : 0;
        if (va && !o)
            return false;
        out.clear();
        while (o && o < _data.size() && _data[o] && out.size() < kMostBytes)
            out += (char)_data[o++];
        return true;
    }

private:
    const std::vector<uint8_t> &_data;
    size_t _pe = 0;
    uint32_t _sections = 0;
    size_t _optional = 0;
    uint32_t _base = 0;
    size_t _table = 0;
    bool _valid = false;
};

void put32(std::vector<uint8_t> &data, size_t o, uint32_t v) {
    for (int i = 0; i < 4; i++)
        data[o + i] = (uint8_t)(v >> (8 * i));
}

uint32_t alignUp(uint32_t v, uint32_t to) {
    return to ? (v + to - 1) / to * to : v;
}

} // namespace

bool readCredits(const std::vector<uint8_t> &exe, std::vector<CreditRecord> &out) {
    out.clear();
    Program program(exe);
    if (!program.valid())
        return false;
    size_t records = program.offset(kTable);
    if (!records)
        return false;
    for (int i = 0; i < kMostRecords; i++) {
        size_t r = records + 12 * i;
        CreditRecord record;
        record.style = program.u32(r + 8);
        if (record.style > 3 || !program.text(program.u32(r), record.heading) ||
            !program.text(program.u32(r + 4), record.name))
            break;
        out.push_back(std::move(record));
    }
    if (out.empty() || (out[0].heading != "Producer" && !program.hasSection(kSection))) {
        out.clear();
        return false;
    }
    return true;
}

Error writeCredits(const std::vector<uint8_t> &exe,
                   const std::map<std::pair<size_t, CreditField>, std::string> &strings, std::vector<uint8_t> &out) {
    std::vector<CreditRecord> records;
    if (!readCredits(exe, records))
        return Error::fail("sgens.exe's credits can't be read");
    Program program(exe);
    const size_t header = program.table() + 40 * (size_t)program.sections();
    const uint32_t headersSize = program.u32(program.optional() + 60);
    if (header + 40 > headersSize || header + 40 > exe.size() ||
        std::any_of(exe.begin() + (std::ptrdiff_t)header, exe.begin() + (std::ptrdiff_t)header + 40,
                    [](uint8_t b) { return b != 0; }))
        return Error::fail("sgens.exe has no room for the credits' section");
    const uint32_t sectionAlign = program.u32(program.optional() + 32);
    const uint32_t fileAlign = program.u32(program.optional() + 36);
    uint32_t end = 0;
    for (uint32_t i = 0; i < program.sections(); i++) {
        size_t s = program.table() + 40 * i;
        end = std::max(end, program.u32(s + 12) + std::max(program.u32(s + 8), program.u32(s + 16)));
    }
    const uint32_t va = alignUp(end, sectionAlign);

    std::vector<uint8_t> blob;
    std::map<std::pair<size_t, CreditField>, uint32_t> at;
    for (const auto &[place, text] : strings) {
        if (place.first >= records.size())
            continue;
        at[place] = (uint32_t)blob.size();
        blob.insert(blob.end(), text.begin(), text.end());
        blob.push_back(0);
    }
    out = exe;
    if (at.empty())
        return Error::success();
    const uint32_t raw = alignUp((uint32_t)out.size(), fileAlign);
    const uint32_t rawSize = alignUp((uint32_t)blob.size(), fileAlign);
    out.resize(raw, 0);
    out.insert(out.end(), blob.begin(), blob.end());
    out.resize((size_t)raw + rawSize, 0);

    std::memcpy(out.data() + header, kSection, 8);
    put32(out, header + 8, (uint32_t)blob.size());
    put32(out, header + 12, va);
    put32(out, header + 16, rawSize);
    put32(out, header + 20, raw);
    // Initialized data, read only.
    put32(out, header + 36, 0x40000040);
    out[program.pe() + 6] = (uint8_t)(program.sections() + 1);
    out[program.pe() + 7] = (uint8_t)((program.sections() + 1) >> 8);
    put32(out, program.optional() + 56, alignUp(va + (uint32_t)blob.size(), sectionAlign));

    const size_t table = program.offset(kTable);
    for (const auto &[place, offset] : at)
        put32(out, table + 12 * place.first + (place.second == CreditField::kName ? 4 : 0),
              program.base() + va + offset);
    return Error::success();
}

} // namespace reluva::stgenerations
