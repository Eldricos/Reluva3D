// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace reluva::text {

/**
 * What the bytes of a Windows program's or file's narrow text stand for, by
 * Windows' own number (docs/common/code-pages.md). In Japanese a character
 * is one byte or two, and the second can be a letter or a backslash, so such
 * text is gone through with nextCharacter(), never a byte at a time.
 */
enum class CodePage : uint16_t {
    kJapanese = 932, ///< Shift-JIS, with NEC's and IBM's characters.
    kWestern = 1252
};

/** Whether `byte` starts a two-byte character: 0x81-0x9f and 0xe0-0xfc in Japanese, none in Western. */
bool isLeadByte(CodePage page, uint8_t byte);

/**
 * How many bytes the character at s[i] has: 2 for a lead byte with anything
 * but a NUL after it, as Windows steps through text, else 1. i must be less
 * than s.size().
 */
size_t characterBytes(CodePage page, std::string_view s, size_t i);

/** The code point at s[i], advancing i past it; U+FFFD for bytes that stand for none. i must be less than s.size(). */
uint32_t nextCharacter(CodePage page, std::string_view s, size_t &i);

/** The code point of a character given as one number, its lead byte the high one; U+FFFD if it's none. */
uint32_t codePointOf(CodePage page, uint16_t code);
/** The other way: nothing if the code page lacks the character. Where it has two codes, the one Windows gives. */
std::optional<uint16_t> codeOf(CodePage page, uint32_t codePoint);

/**
 * Where a character of one byte is in narrow text, the last or the first
 * from `from` on; npos if it isn't there. A second byte that looks like it
 * doesn't count: a path's '\\' and '.' are found with these.
 */
///@{
size_t lastOf(CodePage page, std::string_view s, char c);
size_t firstOf(CodePage page, std::string_view s, char c, size_t from = 0);
///@}
/** Whether narrow text's last character is `c`, one byte. */
bool endsWith(CodePage page, std::string_view s, char c);

/** A letter's other case, for all that Japanese's code page has: Latin, full-width, Greek, Cyrillic, Roman numerals. */
///@{
uint32_t lowerCase(uint32_t codePoint);
uint32_t upperCase(uint32_t codePoint);
///@}
/** Narrow text in lower case, for matching names: in Western only ASCII's letters have cases. */
std::string toLower(CodePage page, std::string_view s);

/** Narrow text as UTF-8. */
std::string toUtf8(CodePage page, std::string_view s);
/** UTF-8 as narrow text, '?' for each character the code page lacks. */
std::string fromUtf8(CodePage page, std::string_view utf8);

} // namespace reluva::text
