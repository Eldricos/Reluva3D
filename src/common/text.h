// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::text {

/** UTF-16 code units as UTF-8; an unpaired surrogate becomes U+FFFD. */
std::string utf16leToUtf8(const uint16_t *units, size_t count);

/**
 * Windows-1252 text (the Western code page of Windows 95 games) as UTF-8;
 * its five unassigned bytes become U+FFFD.
 */
std::string windows1252ToUtf8(std::string_view s);

/** A Windows-1252 byte's code point; an unassigned byte's is U+FFFD. */
uint32_t windows1252CodePoint(uint8_t byte);

/** Encodes a Unicode code point as a Windows-1252 byte, using '?' for characters outside that code page. */
uint8_t toWindows1252(uint32_t codePoint);
/** A Windows-1252 byte's code point; U+FFFD for the five unassigned. */
uint16_t fromWindows1252(uint8_t byte);

/** The character sets a game's text is given in. */
enum class CodePage {
    kAscii,       ///< 0x00-0x7F
    kWindows1252, ///< Windows' Western code page
    kWindows1251, ///< Windows' Cyrillic code page
    kWindows1253, ///< Windows' Greek code page
    kWindows1250, ///< Windows' Central European code page
    kMacRoman,    ///< the Macintosh's Western one, as games ported from it keep their text
    kUnicode,     ///< none: a game that draws by code point, given UTF-8
};

/** The code page's name, for messages: "Windows-1251". */
const char *codePageName(CodePage codePage);

/** Whether `codePage` has the code point: a byte for it, or every one for kUnicode. */
bool codePageHas(CodePage codePage, uint32_t codePoint);

/** A byte's code point in an 8-bit `codePage`; U+FFFD where it has none (kUnicode's past ASCII). */
uint32_t codePageCodePoint(CodePage codePage, uint8_t byte);

/** The code point's byte in an 8-bit `codePage`; '?' where it has none. */
uint8_t codePageByte(CodePage codePage, uint32_t codePoint);

/**
 * Whether a letter given to a game in `text`'s code page is drawn as
 * itself by a font whose bytes are `font`'s letters: both have it, at the
 * same byte. A font of Windows-1252 shows a Cyrillic pack's `Д` (0xC4) as
 * `Ä`.
 */
bool codePageShows(CodePage text, CodePage font, uint32_t codePoint);

/** Text in an 8-bit `codePage` as UTF-8; a byte it has no letter for becomes U+FFFD. */
std::string codePageToUtf8(std::string_view s, CodePage codePage);

/**
 * UTF-8 text in `codePage`, a byte a letter (kUnicode's as it is); a
 * letter it hasn't got becomes '?', and is added to `missing` (once each,
 * in order) where that isn't null.
 */
std::string toCodePage(std::string_view utf8, CodePage codePage, std::u32string *missing = nullptr);

/**
 * One letter typed (UTF-8, as the platform's text input gives it) as a
 * byte of an 8-bit `codePage`, for a game that keeps what's typed as
 * bytes; 0 where `typed` isn't one letter, is a control character, or is
 * one the code page hasn't got, and for kUnicode. Romanian's `ș ț`, with a
 * comma below, are the code page's `ş ţ`, with a cedilla, where it has
 * only those, as Windows-1250 does.
 */
uint8_t typedByte(std::string_view typed, CodePage codePage);

/** Typed text (UTF-8) as `codePage`'s bytes, a letter it hasn't got left out (typedByte). */
std::string typedLetters(std::string_view typed, CodePage codePage);

/**
 * `typed` (UTF-8) added to `field`, a UTF-8 field, whole letter by whole
 * letter, control characters left out, while `field` has fewer than
 * `letters` letters and room for the next in `bytes`.
 */
void addTypedLetters(std::string &field, std::string_view typed, size_t letters, size_t bytes = SIZE_MAX);

/** A UTF-8 `field` without its last letter, as Backspace takes it. */
void eraseLastLetter(std::string &field);

/** Whether the text is UTF-8 with no overlong forms, surrogates or cut-off sequences. */
bool validUtf8(std::string_view text);

/**
 * The code point at s[i] of UTF-8 text, advancing i past it (U+FFFD for a
 * bad sequence). i must be less than s.size().
 */
uint32_t nextUtf8(std::string_view s, size_t &i);

/** Byte length of the first `characters` UTF-8 code points, or the whole string if shorter. */
size_t utf8PrefixBytes(std::string_view s, size_t characters);
/** UTF-8 text cut to at most `bytes`, at the end of a whole code point. */
std::string_view utf8CutBytes(std::string_view s, size_t bytes);

/**
 * Lowercases a UTF-8 string's letters that toUpperLettersUtf8 raises, ẞ
 * as ß, Ÿ as ÿ, and İ as i.
 */
std::string toLowerLettersUtf8(std::string_view s);
/** One letter's small one, as toLowerLettersUtf8 makes it. */
uint32_t toLowerLetter(uint32_t codePoint);
/**
 * Uppercases ASCII and Western European letters (Latin-1's, and Windows-1252's
 * œ š ž ÿ) in a UTF-8 string; ß, which has no capital of one letter, is
 * kept, as are bytes that aren't UTF-8.
 */
std::string toUpperWesternUtf8(std::string_view s);
/** One letter's capital, as toUpperWesternUtf8 makes it. */
uint32_t toUpperWestern(uint32_t codePoint);
/**
 * As toUpperWesternUtf8, Latin Extended-A's, Romanian's ș ț, Greek's and
 * Cyrillic's letters too (T24, T34): ΐ, ΰ, ĸ, ŉ and ſ, which have no
 * capital of one letter, are kept, ς is Σ, and Turkish's ı is I.
 */
std::string toUpperLettersUtf8(std::string_view s);
/** One letter's capital, as toUpperLettersUtf8 makes it. */
uint32_t toUpperLetter(uint32_t codePoint);
/** A code point as UTF-8. */
std::string utf8Of(uint32_t codePoint);

/**
 * A code point as Latin-1 (U+0000-U+00FF) for drawing in fonts limited to
 * it: typographic quotes and dashes become their ASCII forms, a bullet a
 * middle dot, a tab a space, anything else outside Latin-1 '?'.
 */
uint32_t toLatin1(uint32_t cp);

/**
 * Changing and ignoring case, of ASCII letters only: other bytes (UTF-8's
 * among them) are kept and compared as they are.
 */
///@{
std::string toUpper(std::string_view s);
std::string toLower(std::string_view s);
bool equalsIgnoreCase(std::string_view a, std::string_view b);
bool hasSuffixIgnoreCase(std::string_view s, std::string_view suffix);
///@}
/**
 * Whether `s` matches a pattern where '*' is any run of characters and '?'
 * any one, ignoring ASCII case ("MUSIC.?", "*.ovr").
 */
bool matchGlob(std::string_view s, std::string_view pattern);
/** The parts between each `sep` (one more than there are separators). */
std::vector<std::string> split(std::string_view s, char sep);
/** Without the white space at either end. */
std::string trim(std::string_view s);
/** `text` with %1 to %9 replaced by `args` (one missing: nothing); any other % kept. */
std::string withArgs(std::string_view text, const std::vector<std::string> &args);
/** printf's formatting into a string. */
std::string format(const char *fmt, ...)
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((format(printf, 1, 2)))
#endif
    ;

} // namespace reluva::text
