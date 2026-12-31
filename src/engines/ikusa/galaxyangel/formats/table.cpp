// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/formats/table.h"

#include "common/bytes.h"
#include "common/code_page.h"
#include "engines/ikusa/galaxyangel/formats/pak.h"

#include <cstring>
#include <map>

namespace reluva::ikusa::galaxyangel {

namespace {

constexpr size_t kSectionBytes = 8;
constexpr size_t kValueBytes = 24;
constexpr uint32_t kNoNumber = 0xffffffff;
constexpr uint32_t kNamed = 0x80000000; // in a value's key

// One of the file's parts: how many it has, and where they are.
struct Part {
    size_t count = 0;
    const uint8_t *data = nullptr;
};

} // namespace

std::string Table::Section::text(uint32_t number) const {
    for (const Value &value : values)
        if (!value.named && value.number == number)
            return value.text;
    return {};
}

std::string Table::Section::text(std::string_view name) const {
    for (const Value &value : values)
        if (value.named && value.name == name)
            return value.text;
    return {};
}

const Table::Section *Table::find(std::string_view name) const {
    for (const Section &section : sections)
        if (section.name == name)
            return &section;
    return nullptr;
}

Error readTable(const std::vector<uint8_t> &data, Table &out) {
    out = {};
    const Error cutShort = Error::fail("the table is cut short");
    if (data.size() < 4 || readLE32(data.data()) != tagLE('I', 'I', 'D', 'X'))
        return Error::fail("it isn't a table");
    size_t at = 4;
    const auto part = [&](size_t bytesEach, Part &p) {
        if (data.size() - at < 4)
            return false;
        p.count = readLE32(data.data() + at);
        at += 4;
        p.data = data.data() + at;
        if (p.count > (data.size() - at) / bytesEach)
            return false;
        at += p.count * bytesEach;
        return true;
    };
    Part sections;
    Part values;
    Part text;
    if (!part(kSectionBytes, sections) || !part(kValueBytes, values) || !part(1, text))
        return cutShort;
    if (text.count && text.data[text.count - 1])
        return cutShort;
    // The string at an offset, as it is in the file; false past the end.
    const auto string = [&](uint32_t offset, std::string &s) {
        if (offset >= text.count)
            return false;
        s = reinterpret_cast<const char *>(text.data + offset);
        return true;
    };
    std::map<uint32_t, size_t> byHash;
    for (size_t i = 0; i < sections.count; ++i) {
        const uint8_t *p = sections.data + i * kSectionBytes;
        std::string name;
        if (!string(readLE32(p + 4), name))
            return cutShort;
        if (nameHash(name) != readLE32(p))
            return Error::fail("a section of the table hasn't its name's hash");
        byHash[readLE32(p)] = i;
        out.sections.push_back({text::toUtf8(text::CodePage::kJapanese, name), {}});
    }
    for (size_t i = 0; i < values.count; ++i) {
        const uint8_t *p = values.data + i * kValueBytes;
        const auto section = byHash.find(readLE32(p));
        if (section == byHash.end())
            return Error::fail("a value of the table is in no section");
        Table::Value value;
        value.number = readLE32(p + 8);
        value.named = value.number == kNoNumber;
        std::string bytes;
        if (value.named) {
            if (!string(readLE32(p + 12), bytes))
                return cutShort;
            if ((nameHash(bytes) | kNamed) != readLE32(p + 4))
                return Error::fail("a value of the table hasn't its name's hash");
            value.name = text::toUtf8(text::CodePage::kJapanese, bytes);
        }
        if (!string(readLE32(p + 16), bytes))
            return cutShort;
        value.text = text::toUtf8(text::CodePage::kJapanese, bytes);
        out.sections[section->second].values.push_back(std::move(value));
    }
    return Error::success();
}

} // namespace reluva::ikusa::galaxyangel
