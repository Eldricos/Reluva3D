// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/formats/string_table.h"
#include "engines/newworlds/formats/bytes.h"
#include "common/text.h"

namespace reluva::newworlds {

using bytes::u16;
using bytes::u32;

Error StringTable::parse(const std::vector<uint8_t> &data) {
    _strings.clear();
    if (data.size() < 4)
        return Error::fail("string table too small");
    const uint32_t count = u32(data, 0);
    size_t pos = 4;
    std::vector<uint16_t> units;
    for (uint32_t i = 0; i < count; ++i) {
        if (pos + 4 > data.size())
            return Error::fail("string table ends before string " + std::to_string(i) + " of " + std::to_string(count));
        const uint32_t id = u32(data, pos);
        pos += 4;
        units.clear();
        bool terminated = false;
        while (pos + 2 <= data.size()) {
            const uint16_t u = u16(data, pos);
            pos += 2;
            if (u == 0) {
                terminated = true;
                break;
            }
            units.push_back(u);
        }
        if (!terminated)
            return Error::fail("string " + std::to_string(i) + " (id " + std::to_string(id) + ") is not terminated");
        _strings.push_back({id, text::utf16leToUtf8(units.data(), units.size())});
    }
    if (pos != data.size())
        return Error::fail("string table has " + std::to_string(data.size() - pos) + " bytes after its last string");
    return Error::success();
}

bool StringTable::setText(uint32_t id, std::string text) {
    for (String &s : _strings)
        if (s.id == id) {
            s.text = std::move(text);
            return true;
        }
    return false;
}

std::vector<uint8_t> StringTable::write() const {
    std::vector<uint8_t> out;
    auto put16 = [&](uint32_t v) {
        out.push_back(uint8_t(v));
        out.push_back(uint8_t(v >> 8));
    };
    auto put32 = [&](uint32_t v) {
        put16(v & 0xffff);
        put16(v >> 16);
    };
    put32(uint32_t(_strings.size()));
    for (const String &s : _strings) {
        put32(s.id);
        for (size_t i = 0; i < s.text.size();) {
            const uint32_t c = text::nextUtf8(s.text, i);
            if (c == 0)
                continue; // (it would end the string)
            if (c >= 0x10000) {
                put16(0xd800 + ((c - 0x10000) >> 10));
                put16(0xdc00 + ((c - 0x10000) & 0x3ff));
            } else {
                put16(c);
            }
        }
        put16(0);
    }
    return out;
}

const std::string *StringTable::find(uint32_t id) const {
    for (const String &s : _strings)
        if (s.id == id)
            return &s.text;
    return nullptr;
}

} // namespace reluva::newworlds
