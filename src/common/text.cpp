// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/text.h"

#include <cctype>
#include <cstdarg>
#include <cstdio>

namespace reluva::text {

static void appendUtf8(std::string &out, uint32_t cp) {
    if (cp < 0x80) {
        out += char(cp);
    } else if (cp < 0x800) {
        out += char(0xc0 | (cp >> 6));
        out += char(0x80 | (cp & 0x3f));
    } else if (cp < 0x10000) {
        out += char(0xe0 | (cp >> 12));
        out += char(0x80 | ((cp >> 6) & 0x3f));
        out += char(0x80 | (cp & 0x3f));
    } else {
        out += char(0xf0 | (cp >> 18));
        out += char(0x80 | ((cp >> 12) & 0x3f));
        out += char(0x80 | ((cp >> 6) & 0x3f));
        out += char(0x80 | (cp & 0x3f));
    }
}

std::string utf16leToUtf8(const uint16_t *units, size_t count) {
    std::string out;
    out.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        uint32_t u = units[i];
        if (u >= 0xd800 && u < 0xdc00 && i + 1 < count && units[i + 1] >= 0xdc00 && units[i + 1] < 0xe000) {
            appendUtf8(out, 0x10000 + ((u - 0xd800) << 10) + (units[i + 1] - 0xdc00));
            ++i;
        } else if (u >= 0xd800 && u < 0xe000) {
            appendUtf8(out, 0xfffd);
        } else {
            appendUtf8(out, u);
        }
    }
    return out;
}

namespace {

// Windows-1252 differs from Latin-1 at 0x80-0x9f.
constexpr uint16_t k1252Extensions[32] = {0x20ac, 0xfffd, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021,
                                          0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0xfffd, 0x017d, 0xfffd,
                                          0xfffd, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014,
                                          0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0xfffd, 0x017e, 0x0178};

// 0x80-0xff of Windows-1251 and Windows-1253, as the Unicode Consortium's
// mapping tables for them give it (glibc's CP1251 and CP1253 the same).
constexpr uint16_t k1251High[128] = {
    0x0402, 0x0403, 0x201a, 0x0453, 0x201e, 0x2026, 0x2020, 0x2021, 0x20ac, 0x2030, 0x0409, 0x2039, 0x040a,
    0x040c, 0x040b, 0x040f, 0x0452, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0xfffd, 0x2122,
    0x0459, 0x203a, 0x045a, 0x045c, 0x045b, 0x045f, 0x00a0, 0x040e, 0x045e, 0x0408, 0x00a4, 0x0490, 0x00a6,
    0x00a7, 0x0401, 0x00a9, 0x0404, 0x00ab, 0x00ac, 0x00ad, 0x00ae, 0x0407, 0x00b0, 0x00b1, 0x0406, 0x0456,
    0x0491, 0x00b5, 0x00b6, 0x00b7, 0x0451, 0x2116, 0x0454, 0x00bb, 0x0458, 0x0405, 0x0455, 0x0457, 0x0410,
    0x0411, 0x0412, 0x0413, 0x0414, 0x0415, 0x0416, 0x0417, 0x0418, 0x0419, 0x041a, 0x041b, 0x041c, 0x041d,
    0x041e, 0x041f, 0x0420, 0x0421, 0x0422, 0x0423, 0x0424, 0x0425, 0x0426, 0x0427, 0x0428, 0x0429, 0x042a,
    0x042b, 0x042c, 0x042d, 0x042e, 0x042f, 0x0430, 0x0431, 0x0432, 0x0433, 0x0434, 0x0435, 0x0436, 0x0437,
    0x0438, 0x0439, 0x043a, 0x043b, 0x043c, 0x043d, 0x043e, 0x043f, 0x0440, 0x0441, 0x0442, 0x0443, 0x0444,
    0x0445, 0x0446, 0x0447, 0x0448, 0x0449, 0x044a, 0x044b, 0x044c, 0x044d, 0x044e, 0x044f};
constexpr uint16_t k1253High[128] = {
    0x20ac, 0xfffd, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0xfffd, 0x2030, 0xfffd, 0x2039, 0xfffd,
    0xfffd, 0xfffd, 0xfffd, 0xfffd, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0xfffd, 0x2122,
    0xfffd, 0x203a, 0xfffd, 0xfffd, 0xfffd, 0xfffd, 0x00a0, 0x0385, 0x0386, 0x00a3, 0x00a4, 0x00a5, 0x00a6,
    0x00a7, 0x00a8, 0x00a9, 0xfffd, 0x00ab, 0x00ac, 0x00ad, 0x00ae, 0x2015, 0x00b0, 0x00b1, 0x00b2, 0x00b3,
    0x0384, 0x00b5, 0x00b6, 0x00b7, 0x0388, 0x0389, 0x038a, 0x00bb, 0x038c, 0x00bd, 0x038e, 0x038f, 0x0390,
    0x0391, 0x0392, 0x0393, 0x0394, 0x0395, 0x0396, 0x0397, 0x0398, 0x0399, 0x039a, 0x039b, 0x039c, 0x039d,
    0x039e, 0x039f, 0x03a0, 0x03a1, 0xfffd, 0x03a3, 0x03a4, 0x03a5, 0x03a6, 0x03a7, 0x03a8, 0x03a9, 0x03aa,
    0x03ab, 0x03ac, 0x03ad, 0x03ae, 0x03af, 0x03b0, 0x03b1, 0x03b2, 0x03b3, 0x03b4, 0x03b5, 0x03b6, 0x03b7,
    0x03b8, 0x03b9, 0x03ba, 0x03bb, 0x03bc, 0x03bd, 0x03be, 0x03bf, 0x03c0, 0x03c1, 0x03c2, 0x03c3, 0x03c4,
    0x03c5, 0x03c6, 0x03c7, 0x03c8, 0x03c9, 0x03ca, 0x03cb, 0x03cc, 0x03cd, 0x03ce, 0xfffd};

// Where `codePage` keeps its letters past ASCII; null for kAscii and kUnicode.
const uint16_t *highHalf(CodePage codePage) {
    switch (codePage) {
    case CodePage::kWindows1251:
        return k1251High;
    case CodePage::kWindows1253:
        return k1253High;
    default:
        return nullptr;
    }
}

} // namespace

std::string windows1252ToUtf8(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char ch : s)
        appendUtf8(out, windows1252CodePoint(uint8_t(ch)));
    return out;
}

uint32_t windows1252CodePoint(uint8_t byte) {
    return byte >= 0x80 && byte < 0xa0 ? k1252Extensions[byte - 0x80] : byte;
}

uint8_t toWindows1252(uint32_t codePoint) {
    if (codePoint < 0x80 || (codePoint >= 0xa0 && codePoint <= 0xff))
        return uint8_t(codePoint);
    if (codePoint < 0xfffd) {
        for (uint8_t index = 0; index < 32; ++index)
            if (k1252Extensions[index] == codePoint)
                return uint8_t(0x80 + index);
    }
    return '?';
}

const char *codePageName(CodePage codePage) {
    switch (codePage) {
    case CodePage::kAscii:
        return "ASCII";
    case CodePage::kWindows1252:
        return "Windows-1252";
    case CodePage::kWindows1251:
        return "Windows-1251";
    case CodePage::kWindows1253:
        return "Windows-1253";
    case CodePage::kUnicode:
        break;
    }
    return "Unicode";
}

uint32_t codePageCodePoint(CodePage codePage, uint8_t byte) {
    if (byte < 0x80)
        return byte;
    if (codePage == CodePage::kWindows1252)
        return windows1252CodePoint(byte);
    const uint16_t *high = highHalf(codePage);
    return high ? high[byte - 0x80] : 0xfffd;
}

uint8_t codePageByte(CodePage codePage, uint32_t codePoint) {
    if (codePoint < 0x80)
        return uint8_t(codePoint);
    if (codePage == CodePage::kWindows1252)
        return toWindows1252(codePoint);
    if (const uint16_t *high = highHalf(codePage); high && codePoint < 0xfffd)
        for (unsigned index = 0; index < 128; ++index)
            if (high[index] == codePoint)
                return uint8_t(0x80 + index);
    return '?';
}

std::string codePageToUtf8(std::string_view s, CodePage codePage) {
    std::string out;
    out.reserve(s.size());
    for (char ch : s)
        appendUtf8(out, codePageCodePoint(codePage, uint8_t(ch)));
    return out;
}

bool codePageHas(CodePage codePage, uint32_t codePoint) {
    if (codePoint < 0x80 || codePage == CodePage::kUnicode)
        return true;
    return codePageByte(codePage, codePoint) != '?';
}

bool codePageShows(CodePage text, CodePage font, uint32_t codePoint) {
    if (!codePageHas(text, codePoint) || !codePageHas(font, codePoint))
        return false;
    // Text and a font by code point have no bytes to differ at.
    if (text == font || text == CodePage::kUnicode || font == CodePage::kUnicode)
        return true;
    return codePageByte(text, codePoint) == codePageByte(font, codePoint);
}

std::string toCodePage(std::string_view utf8, CodePage codePage, std::u32string *missing) {
    if (codePage == CodePage::kUnicode)
        return std::string(utf8);
    std::string out;
    out.reserve(utf8.size());
    for (size_t i = 0; i < utf8.size();) {
        const uint32_t c = nextUtf8(utf8, i);
        if (codePageHas(codePage, c)) {
            out += char(codePageByte(codePage, c));
            continue;
        }
        out += '?';
        if (missing && missing->find(char32_t(c)) == std::u32string::npos)
            *missing += char32_t(c);
    }
    return out;
}

bool validUtf8(std::string_view text) {
    size_t i = 0;
    while (i < text.size()) {
        const auto lead = static_cast<unsigned char>(text[i++]);
        if (lead < 0x80)
            continue;
        unsigned count = 0;
        uint32_t code = 0;
        uint32_t minimum = 0;
        if (lead >= 0xc2 && lead <= 0xdf) {
            count = 1;
            code = lead & 0x1f;
            minimum = 0x80;
        } else if (lead >= 0xe0 && lead <= 0xef) {
            count = 2;
            code = lead & 0x0f;
            minimum = 0x800;
        } else if (lead >= 0xf0 && lead <= 0xf4) {
            count = 3;
            code = lead & 0x07;
            minimum = 0x10000;
        } else {
            return false;
        }
        if (text.size() - i < count)
            return false;
        while (count--) {
            const auto byte = static_cast<unsigned char>(text[i++]);
            if ((byte & 0xc0) != 0x80)
                return false;
            code = (code << 6) | (byte & 0x3f);
        }
        if (code < minimum || code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff))
            return false;
    }
    return true;
}

uint32_t nextUtf8(std::string_view s, size_t &i) {
    const auto b = [&](size_t k) { return uint8_t(s[k]); };
    const uint8_t c = b(i++);
    int extra = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
    if (c >= 0x80 && extra == 0)
        return 0xfffd;
    uint32_t cp = extra == 3 ? c & 0x07u : extra == 2 ? c & 0x0fu : extra == 1 ? c & 0x1fu : c;
    for (; extra > 0; --extra) {
        if (i >= s.size() || (b(i) & 0xc0) != 0x80)
            return 0xfffd;
        cp = cp << 6 | (b(i++) & 0x3fu);
    }
    return cp;
}

size_t utf8PrefixBytes(std::string_view s, size_t characters) {
    size_t end = 0;
    for (size_t n = 0; n < characters && end < s.size(); ++n)
        nextUtf8(s, end);
    return end;
}

std::string toLowerWesternUtf8(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        uint32_t cp = nextUtf8(s, i);
        if ((cp >= 'A' && cp <= 'Z') || (cp >= 0xc0 && cp <= 0xd6) || (cp >= 0xd8 && cp <= 0xde))
            cp += 0x20;
        else if (cp == U'Œ' || cp == U'Š' || cp == U'Ž')
            ++cp;
        else if (cp == U'Ÿ')
            cp = U'ÿ';
        else if (cp == U'ẞ')
            cp = U'ß';
        appendUtf8(out, cp);
    }
    return out;
}

namespace {

// `s` with each letter `upper` makes, bytes that aren't UTF-8 kept.
std::string upperUtf8(std::string_view s, uint32_t (*upper)(uint32_t)) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        const size_t from = i;
        uint32_t cp = nextUtf8(s, i);
        if (cp == 0xfffd && s.substr(from, i - from) != "\xEF\xBF\xBD") {
            out.append(s.substr(from, std::max<size_t>(1, i - from)));
            i = std::max(i, from + 1);
            continue;
        }
        appendUtf8(out, upper(cp));
    }
    return out;
}

} // namespace

std::string toUpperWesternUtf8(std::string_view s) {
    return upperUtf8(s, toUpperWestern);
}

std::string toUpperLettersUtf8(std::string_view s) {
    return upperUtf8(s, toUpperLetter);
}

uint32_t toUpperLetter(uint32_t cp) {
    if (cp == 0x3c2) // final sigma
        return 0x3a3;
    if ((cp >= 0x3b1 && cp <= 0x3c1) || (cp >= 0x3c3 && cp <= 0x3cb) || (cp >= 0x430 && cp <= 0x44f))
        return cp - 0x20;
    if (cp >= 0x450 && cp <= 0x45f)
        return cp - 0x50;
    switch (cp) {
    case 0x3ac:
        return 0x386; // ά
    case 0x3ad:
    case 0x3ae:
    case 0x3af:
        return cp - 0x25; // έ ή ί
    case 0x3cc:
        return 0x38c; // ό
    case 0x3cd:
    case 0x3ce:
        return cp - 0x3f; // ύ ώ
    case 0x491:
        return 0x490; // ґ
    default:
        return toUpperWestern(cp);
    }
}

uint32_t toUpperWestern(uint32_t cp) {
    if ((cp >= 'a' && cp <= 'z') || (cp >= 0xe0 && cp <= 0xf6) || (cp >= 0xf8 && cp <= 0xfe))
        return cp - 0x20;
    if (cp == U'œ' || cp == U'š' || cp == U'ž')
        return cp - 1;
    if (cp == U'ÿ')
        return U'Ÿ';
    return cp;
}

std::string utf8Of(uint32_t cp) {
    std::string out;
    appendUtf8(out, cp);
    return out;
}

uint32_t toLatin1(uint32_t cp) {
    switch (cp) {
    case '\t':
        return ' ';
    case 0x2018:
    case 0x2019:
        return '\'';
    case 0x201c:
    case 0x201d:
        return '"';
    case 0x2013:
    case 0x2014:
        return '-';
    case 0x2022:
        return 0xb7; // a bullet as a middle dot
    default:
        return cp <= 0xff ? cp : '?';
    }
}

std::string toLower(std::string_view s) {
    std::string out(s);
    for (char &c : out)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

bool hasSuffixIgnoreCase(std::string_view s, std::string_view suffix) {
    return suffix.size() <= s.size() && equalsIgnoreCase(s.substr(s.size() - suffix.size()), suffix);
}

bool matchGlob(std::string_view s, std::string_view pattern) {
    size_t i = 0;
    size_t p = 0;
    // the last '*' and where it was tried from
    size_t star = std::string_view::npos;
    size_t mark = 0;
    while (i < s.size()) {
        if (p < pattern.size() && pattern[p] == '*') {
            star = p++;
            mark = i;
        } else if (p < pattern.size() && (pattern[p] == '?' || std::tolower(static_cast<unsigned char>(pattern[p])) ==
                                                                   std::tolower(static_cast<unsigned char>(s[i])))) {
            ++p;
            ++i;
        } else if (star != std::string_view::npos) {
            p = star + 1;
            i = ++mark;
        } else {
            return false;
        }
    }
    while (p < pattern.size() && pattern[p] == '*')
        ++p;
    return p == pattern.size();
}

std::string toUpper(std::string_view s) {
    std::string out(s);
    for (char &c : out)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

bool equalsIgnoreCase(std::string_view a, std::string_view b) {
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::toupper(static_cast<unsigned char>(a[i])) != std::toupper(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

std::vector<std::string> split(std::string_view s, char sep) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == sep) {
            out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    out.push_back(cur);
    return out;
}

std::string trim(std::string_view s) {
    size_t b = 0;
    size_t e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b])))
        b++;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1])))
        e--;
    return std::string(s.substr(b, e - b));
}

std::string format(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    va_list copy;
    va_copy(copy, args);
    const int len = std::vsnprintf(nullptr, 0, fmt, copy);
    va_end(copy);
    std::string out;
    if (len > 0) {
        out.resize(size_t(len) + 1);
        std::vsnprintf(out.data(), out.size(), fmt, args);
        out.resize(size_t(len));
    }
    va_end(args);
    return out;
}

} // namespace reluva::text
