// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/code_page.h"

#include "common/code_page_table.h"
#include "common/text.h"

#include <array>
#include <span>
#include <vector>

namespace reluva::text {

namespace {

constexpr uint32_t kNone = 0xfffd;
// The codes left for the user's own characters, which Microsoft's table
// gives Unicode's private use area.
constexpr uint8_t kFirstUserLead = 0xf0;
constexpr uint8_t kLastUserLead = 0xf9;
constexpr uint32_t kFirstUserCodePoint = 0xe000;
constexpr uint32_t kTrails = 0xfc - 0x40; // 0x40 to 0xfc without 0x7f

// The place of a second byte among those a character can have.
std::optional<uint32_t> trailIndex(uint8_t trail) {
    if (trail < 0x40 || trail == 0x7f || trail > 0xfc)
        return std::nullopt;
    return trail - 0x40u - (trail > 0x7f ? 1 : 0);
}

// Code page 932's table, both ways. 0 is for none, but for NUL's own.
struct Japanese {
    std::vector<uint16_t> codePoints = std::vector<uint16_t>(0x10000);
    std::vector<uint16_t> codes = std::vector<uint16_t>(0x10000);

    Japanese() {
        // 396 characters have two codes or three. Windows writes the first,
        // but takes NEC's copies of IBM's characters (0xed and 0xee) last.
        const auto necCopy = [](uint16_t code) { return code >> 8 == 0xed || code >> 8 == 0xee; };
        const std::span entries(embedded::kCodePage932, embedded::kCodePage932Count);
        for (const bool copies : {false, true})
            for (const auto &[code, codePoint] : entries)
                if (necCopy(code) == copies)
                    add(code, codePoint);
        for (uint32_t lead = kFirstUserLead; lead <= kLastUserLead; ++lead)
            for (uint32_t trail = 0x40; trail <= 0xfc; ++trail)
                if (const auto index = trailIndex(uint8_t(trail)))
                    add(lead << 8 | trail, kFirstUserCodePoint + (lead - kFirstUserLead) * kTrails + *index);
        // The bytes that start nothing: CP932.TXT leaves them out, and
        // Microsoft's best fit table (bestfit932.txt) has them.
        add(0x80, 0x80);
        add(0xa0, 0xf8f0);
        for (uint32_t i = 0; i < 3; ++i)
            add(0xfd + i, 0xf8f1 + i);
    }

    void add(uint32_t code, uint32_t codePoint) {
        codePoints[code] = uint16_t(codePoint);
        if (!codes[codePoint])
            codes[codePoint] = uint16_t(code);
    }
};

const Japanese &japanese() {
    static const Japanese kTable;
    return kTable;
}

} // namespace

bool isLeadByte(CodePage page, uint8_t byte) {
    return page == CodePage::kJapanese && ((byte >= 0x81 && byte <= 0x9f) || (byte >= 0xe0 && byte <= 0xfc));
}

size_t characterBytes(CodePage page, std::string_view s, size_t i) {
    return isLeadByte(page, uint8_t(s[i])) && i + 1 < s.size() && s[i + 1] ? 2 : 1;
}

uint32_t nextCharacter(CodePage page, std::string_view s, size_t &i) {
    const size_t bytes = characterBytes(page, s, i);
    const uint8_t first = uint8_t(s[i]);
    const uint32_t code = bytes == 2 ? uint32_t(first) << 8 | uint8_t(s[i + 1]) : first;
    i += bytes;
    return codePointOf(page, uint16_t(code));
}

uint32_t codePointOf(CodePage page, uint16_t code) {
    if (page == CodePage::kWestern)
        return code < 0x100 ? fromWindows1252(uint8_t(code)) : kNone;
    const uint16_t codePoint = japanese().codePoints[code];
    return codePoint || !code ? codePoint : kNone;
}

std::optional<uint16_t> codeOf(CodePage page, uint32_t codePoint) {
    if (page == CodePage::kWestern) {
        const uint8_t byte = toWindows1252(codePoint);
        return byte != '?' || codePoint == '?' ? std::optional<uint16_t>(byte) : std::nullopt;
    }
    if (codePoint > 0xffff)
        return std::nullopt;
    const uint16_t code = japanese().codes[codePoint];
    return code || !codePoint ? std::optional(code) : std::nullopt;
}

std::string toUtf8(CodePage page, std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();)
        appendUtf8(out, nextCharacter(page, s, i));
    return out;
}

std::string fromUtf8(CodePage page, std::string_view utf8) {
    std::string out;
    out.reserve(utf8.size());
    for (size_t i = 0; i < utf8.size();) {
        const uint16_t code = codeOf(page, nextUtf8(utf8, i)).value_or('?');
        if (code > 0xff)
            out += char(code >> 8);
        out += char(code);
    }
    return out;
}

} // namespace reluva::text
