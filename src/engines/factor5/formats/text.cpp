// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/text.h"

#include "common/bytes.h"
#include "engines/factor5/formats/read.h"

#include <algorithm>
#include <utility>

namespace reluva::factor5 {

namespace {

constexpr size_t kHeader = 4;

// Each byte is stored XORed with the one before it as stored.
std::string decode(std::span<const uint8_t> bytes, uint8_t key) {
    std::string out;
    for (const uint8_t b : bytes) {
        out.push_back(char(b ^ key));
        key = b;
    }
    return out;
}

} // namespace

Error parseText(std::span<const uint8_t> data, TextTable &out) {
    out.languages.clear();
    const Error damaged = Error::fail("The text is damaged");
    if (data.size() < kHeader)
        return damaged;
    const size_t languages = readLE16(data.data());
    const size_t strings = readLE16(&data[2]);
    if (languages == 0 || strings == 0 || !inside(data, kHeader, (languages + 1) * 4))
        return damaged;
    // Whether each string starts its own chain (the speech's subtitles) or
    // a language's strings are one: the second string of English tells,
    // since its tag starts with a backslash.
    bool own = false;
    for (size_t l = 0; l < languages; ++l) {
        const size_t start = readLE32(&data[kHeader + l * 4]);
        const size_t end = readLE32(&data[kHeader + (l + 1) * 4]);
        if (start > end || end > data.size() || end - start < strings * 2)
            return damaged;
        const std::span<const uint8_t> block = data.subspan(start, end - start);
        std::vector<TextTable::Entry> entries;
        for (size_t s = 0; s < strings; ++s) {
            const size_t from = readLE16(&block[s * 2]);
            const size_t to = s + 1 < strings ? readLE16(&block[(s + 1) * 2]) : block.size();
            if (from < strings * 2 || from >= to || to > block.size())
                return damaged;
            if (l == 0 && s == 1)
                own = uint8_t(block[from] ^ kTextKey) == '\\';
            const uint8_t key = s == 0 || own ? kTextKey : block[from - 1];
            std::string text = decode(block.subspan(from, to - from), key);
            const size_t zero = text.find('\0');
            if (zero == std::string::npos)
                return damaged;
            text.resize(zero);
            TextTable::Entry entry;
            const size_t tagEnd = text.starts_with('\\') ? text.find('\\', 1) : std::string::npos;
            if (tagEnd != std::string::npos) {
                entry.tag = text.substr(1, tagEnd - 1);
                text.erase(0, tagEnd + 1);
            }
            entry.text = std::move(text);
            entries.push_back(std::move(entry));
        }
        out.languages.push_back(std::move(entries));
    }
    return Error::success();
}

} // namespace reluva::factor5
