// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MSVCR70.dll's and MSVCR71.dll's text: more of the "C" locale's strings
// and characters, the multibyte functions (whose code page, 1252, has one
// byte a character, so they're the plain ones), and UTF-16.

#include "emulation/x86/crt7.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/wide_text.h"

#include "common/text.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>

namespace reluva::x86 {

namespace {

// ctype.h's bits for a character of the "C" locale.
uint16_t characterClass(int ch) {
    if (ch < 0 || ch > 127)
        return 0;
    uint16_t bits = 0;
    if (std::isupper(ch))
        bits |= 0x01;
    if (std::islower(ch))
        bits |= 0x02;
    if (std::isdigit(ch))
        bits |= 0x04;
    if (std::isspace(ch))
        bits |= 0x08;
    if (std::ispunct(ch))
        bits |= 0x10;
    if (std::iscntrl(ch))
        bits |= 0x20;
    if (ch == ' ')
        bits |= 0x40;
    if (std::isxdigit(ch))
        bits |= 0x80;
    return bits;
}

constexpr uint16_t kAlpha = 0x103;
constexpr uint16_t kGraph = kAlpha | 0x04 | 0x10;

int upperAscii(int ch) {
    return ch >= 'a' && ch <= 'z' ? ch - 32 : ch;
}

// strerror's texts, by errno.
constexpr std::array<const char *, 43> kErrors{"No error",
                                               "Operation not permitted",
                                               "No such file or directory",
                                               "No such process",
                                               "Interrupted function call",
                                               "Input/output error",
                                               "No such device or address",
                                               "Arg list too long",
                                               "Exec format error",
                                               "Bad file descriptor",
                                               "No child processes",
                                               "Resource temporarily unavailable",
                                               "Not enough space",
                                               "Permission denied",
                                               "Bad address",
                                               "Unknown error",
                                               "Resource device",
                                               "File exists",
                                               "Improper link",
                                               "No such device",
                                               "Not a directory",
                                               "Is a directory",
                                               "Invalid argument",
                                               "Too many open files in system",
                                               "Too many open files",
                                               "Inappropriate I/O control operation",
                                               "Unknown error",
                                               "File too large",
                                               "No space left on device",
                                               "Invalid seek",
                                               "Read-only file system",
                                               "Too many links",
                                               "Broken pipe",
                                               "Domain error",
                                               "Result too large",
                                               "Unknown error",
                                               "Resource deadlock avoided",
                                               "Unknown error",
                                               "Filename too long",
                                               "No locks available",
                                               "Function not implemented",
                                               "Directory not empty",
                                               "Illegal byte sequence"};

std::u16string units(const Cpu &c, uint32_t at) {
    std::u16string out;
    for (; c.valid(at, 2) && c.read16(at); at += 2)
        out.push_back(char16_t(c.read16(at)));
    return out;
}

void putUnits(Cpu &c, uint32_t to, const std::u16string &text) {
    for (size_t i = 0; i < text.size(); ++i)
        c.write16(to + 2 * uint32_t(i), uint16_t(text[i]));
    c.write16(to + 2 * uint32_t(text.size()), 0);
}

// The text for the number functions, a character for each unit.
std::string digits(const Cpu &c, uint32_t at) {
    std::string out;
    for (const char16_t unit : units(c, at))
        out.push_back(unit < 128 ? char(unit) : '?');
    return out;
}

std::string inRadix(uint64_t value, uint32_t radix, bool isSigned) {
    radix = std::clamp(radix, 2u, 36u);
    const bool negative = isSigned && radix == 10 && int64_t(value) < 0;
    if (negative)
        value = 0 - value;
    std::string out;
    do {
        const uint32_t d = uint32_t(value % radix);
        out.push_back(char(d < 10 ? '0' + d : 'a' + d - 10));
        value /= radix;
    } while (value);
    if (negative)
        out.push_back('-');
    std::reverse(out.begin(), out.end());
    return out;
}

} // namespace

void Crt7::addText() {
    // Characters.
    const auto is = [this](const char *name, uint16_t mask) {
        provideCdecl(name, [mask](Cpu &cpu) { return uint32_t(characterClass(int32_t(cpu.arg(0))) & mask); });
    };
    is("isgraph", kGraph);
    provideCdecl("_isctype", [](Cpu &cpu) { return uint32_t(characterClass(int32_t(cpu.arg(0)))) & cpu.arg(1); });
    provideCdecl("__isascii", [](Cpu &cpu) { return cpu.arg(0) < 128 ? 1u : 0u; });
    provideCdecl("__toascii", [](Cpu &cpu) { return cpu.arg(0) & 127; });
    provideCdecl("__iscsym", [](Cpu &cpu) {
        return cpu.arg(0) == '_' || characterClass(int32_t(cpu.arg(0))) & (kAlpha | 4) ? 1u : 0u;
    });
    provideCdecl("__iscsymf",
                 [](Cpu &cpu) { return cpu.arg(0) == '_' || characterClass(int32_t(cpu.arg(0))) & kAlpha ? 1u : 0u; });
    alias("_toupper", "toupper");
    alias("_tolower", "tolower");
    // The table ctype.h's macros read: EOF's entry, then 256 characters'.
    const uint32_t table = s->alloc(2 * 257);
    for (int ch = 0; ch < 256; ++ch)
        c.write16(table + 2 * uint32_t(ch + 1), characterClass(ch));
    data("_ctype", table);
    for (const char *name : {"_pctype", "_pwctype"}) {
        const uint32_t pointer = s->alloc(4);
        c.write32(pointer, table + 2);
        data(name, pointer);
        provideCdecl(("__p_" + std::string(name)).c_str(), [pointer](Cpu &) { return pointer; });
    }
    provideCdecl("__pctype_func", [table](Cpu &) { return table + 2; });
    const uint32_t longest = s->alloc(4);
    c.write32(longest, 1);
    data("__mb_cur_max", longest);
    provideCdecl("__p___mb_cur_max", [longest](Cpu &) { return longest; });
    provideCdecl("___mb_cur_max_func", [](Cpu &) { return 1u; });

    // Locales: "C" alone.
    const uint32_t locale = s->alloc(2);
    c.writeString(locale, "C", 2);
    provideCdecl("setlocale", [this, locale](Cpu &cpu) {
        const std::string name = cpu.arg(1) ? s->str(cpu.arg(1)) : "";
        return name.empty() || name == "C" ? locale : 0u;
    });
    // lconv: ten strings, the first the decimal point and the rest empty,
    // then eight characters, each CHAR_MAX: not known.
    const uint32_t point = s->alloc(2);
    c.writeString(point, ".", 2);
    const uint32_t conventions = s->alloc(48);
    for (uint32_t i = 0; i < 10; ++i)
        c.write32(conventions + 4 * i, i ? point + 1 : point);
    for (uint32_t i = 40; i < 48; ++i)
        c.write8(conventions + i, 127);
    provideCdecl("localeconv", [conventions](Cpu &) { return conventions; });

    // Strings.
    alias("strcoll", "strcmp");
    alias("_strncoll", "strncmp");
    alias("_stricoll", "_stricmp");
    alias("_strnicoll", "_strnicmp");
    provideCdecl("strxfrm", [this](Cpu &cpu) {
        const std::string from = s->str(cpu.arg(1));
        if (from.size() < cpu.arg(2))
            cpu.writeString(cpu.arg(0), from, uint32_t(from.size() + 1));
        return uint32_t(from.size());
    });
    provideCdecl("_strrev", [this](Cpu &cpu) {
        const size_t n = s->length(cpu.arg(0));
        char *text = s->writing(cpu.arg(0), n);
        std::reverse(text, text + n);
        return cpu.arg(0);
    });
    provideCdecl("_strset", [this](Cpu &cpu) {
        const size_t n = s->length(cpu.arg(0));
        std::memset(s->writing(cpu.arg(0), n), int(cpu.arg(1) & 0xff), n);
        return cpu.arg(0);
    });
    provideCdecl("_strnset", [this](Cpu &cpu) {
        const size_t n = std::min<size_t>(s->length(cpu.arg(0)), cpu.arg(2));
        std::memset(s->writing(cpu.arg(0), n), int(cpu.arg(1) & 0xff), n);
        return cpu.arg(0);
    });
    provideCdecl("_memicmp", [](Cpu &cpu) {
        for (uint32_t i = 0; i < cpu.arg(2); ++i) {
            const int a = lowerAscii(cpu.read8(cpu.arg(0) + i));
            const int b = lowerAscii(cpu.read8(cpu.arg(1) + i));
            if (a != b)
                return uint32_t(a - b);
        }
        return 0u;
    });
    provideCdecl("_memccpy", [](Cpu &cpu) { // (to, from, last, count)
        for (uint32_t i = 0; i < cpu.arg(3); ++i) {
            const uint8_t byte = cpu.read8(cpu.arg(1) + i);
            cpu.write8(cpu.arg(0) + i, byte);
            if (byte == (cpu.arg(2) & 0xff))
                return cpu.arg(0) + i + 1;
        }
        return 0u;
    });
    provideCdecl("_swab", [](Cpu &cpu) {
        for (uint32_t i = 0; i + 1 < cpu.arg(2) && int32_t(cpu.arg(2)) > 0; i += 2) {
            const uint8_t first = cpu.read8(cpu.arg(0) + i);
            cpu.write8(cpu.arg(1) + i, cpu.read8(cpu.arg(0) + i + 1));
            cpu.write8(cpu.arg(1) + i + 1, first);
        }
        return 0u;
    });
    provideCdecl("strerror", [this](Cpu &cpu) {
        cpu.writeString(text, cpu.arg(0) < kErrors.size() ? kErrors[cpu.arg(0)] : "Unknown error", 1024);
        return text;
    });
    // Searches, by the program's comparison: (key, base, count, size, compare).
    provideCdecl("bsearch", [this](Cpu &cpu) {
        uint32_t low = 0;
        uint32_t high = cpu.arg(2);
        while (low < high) {
            const uint32_t middle = low + (high - low) / 2;
            const uint32_t at = cpu.arg(1) + middle * cpu.arg(3);
            const int32_t order = int32_t(callBack(cpu.arg(4), {cpu.arg(0), at}));
            if (!order)
                return at;
            if (order < 0)
                high = middle;
            else
                low = middle + 1;
        }
        return 0u;
    });
    provideCdecl("_lfind", [this](Cpu &cpu) { // the count by its address
        const uint32_t count = cpu.read32(cpu.arg(2));
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t at = cpu.arg(1) + i * cpu.arg(3);
            if (!callBack(cpu.arg(4), {cpu.arg(0), at}))
                return at;
        }
        return 0u;
    });

    // Numbers of 64 bits.
    large("_atoi64", [this](Cpu &cpu) { return uint64_t(std::strtoll(s->str(cpu.arg(0)).c_str(), nullptr, 10)); });
    const auto parse = [this](Cpu &cpu, bool isSigned) {
        const std::string from = s->str(cpu.arg(0));
        char *end = nullptr;
        const uint64_t v = isSigned ? uint64_t(std::strtoll(from.c_str(), &end, int(cpu.arg(2))))
                                    : uint64_t(std::strtoull(from.c_str(), &end, int(cpu.arg(2))));
        if (cpu.arg(1))
            cpu.write32(cpu.arg(1), cpu.arg(0) + uint32_t(end - from.c_str()));
        return v;
    };
    large("_strtoi64", [parse](Cpu &cpu) { return parse(cpu, true); });
    large("_strtoui64", [parse](Cpu &cpu) { return parse(cpu, false); });
    for (const bool isSigned : {true, false})
        provideCdecl(isSigned ? "_i64toa" : "_ui64toa", [isSigned](Cpu &cpu) {
            const std::string out = inRadix(uint64_t(cpu.arg(1)) << 32 | cpu.arg(0), cpu.arg(3), isSigned);
            cpu.writeString(cpu.arg(2), out, uint32_t(out.size() + 1));
            return cpu.arg(2);
        });

    // Formatted text, %S and %ls among its conversions.
    const auto format = [this](uint32_t from, uint32_t args) {
        return formatWideArguments(p, s->str(from), args, false);
    };
    const auto whole = [](Cpu &cpu, const std::string &out) {
        cpu.writeString(cpu.arg(0), out, uint32_t(out.size() + 1));
        return uint32_t(out.size());
    };
    // -1, and no NUL, if it doesn't fit; without one if it just does.
    const auto bounded = [](Cpu &cpu, const std::string &out) {
        const uint32_t size = cpu.arg(1);
        for (uint32_t i = 0; i < std::min<size_t>(out.size() + 1, size); ++i)
            cpu.write8(cpu.arg(0) + i, i < out.size() ? uint8_t(out[i]) : 0);
        return out.size() <= size ? uint32_t(out.size()) : 0xffffffffu;
    };
    provideCdecl("sprintf", [format, whole](Cpu &cpu) { return whole(cpu, format(cpu.arg(1), argsAfter(cpu, 2))); });
    provideCdecl("vsprintf", [format, whole](Cpu &cpu) { return whole(cpu, format(cpu.arg(1), cpu.arg(2))); });
    provideCdecl("_snprintf",
                 [format, bounded](Cpu &cpu) { return bounded(cpu, format(cpu.arg(2), argsAfter(cpu, 3))); });
    provideCdecl("_vsnprintf", [format, bounded](Cpu &cpu) { return bounded(cpu, format(cpu.arg(2), cpu.arg(3))); });
    provideCdecl("_scprintf", [format](Cpu &cpu) { return uint32_t(format(cpu.arg(0), argsAfter(cpu, 1)).size()); });
    provideCdecl("_vscprintf", [format](Cpu &cpu) { return uint32_t(format(cpu.arg(0), cpu.arg(1)).size()); });

    // Multibyte text.
    static constexpr std::pair<const char *, const char *> kSame[] = {
        {"_mbscpy", "strcpy"},       {"_mbscat", "strcat"},      {"_mbsncpy", "strncpy"},    {"_mbsncat", "strncat"},
        {"_mbsnbcpy", "strncpy"},    {"_mbsnbcat", "strncat"},   {"_mbscmp", "strcmp"},      {"_mbsncmp", "strncmp"},
        {"_mbsnbcmp", "strncmp"},    {"_mbsicmp", "_stricmp"},   {"_mbsnicmp", "_strnicmp"}, {"_mbslen", "strlen"},
        {"_mbsnbicmp", "_strnicmp"}, {"_mbschr", "strchr"},      {"_mbsrchr", "strrchr"},    {"_mbsstr", "strstr"},
        {"_mbsspn", "strspn"},       {"_mbscspn", "strcspn"},    {"_mbspbrk", "strpbrk"},    {"_mbstok", "strtok"},
        {"_mbslwr", "_strlwr"},      {"_mbsupr", "_strupr"},     {"_mbsdup", "_strdup"},     {"_mbsrev", "_strrev"},
        {"_mbscoll", "strcmp"},      {"_mbsicoll", "_stricmp"},  {"_mbstrlen", "strlen"},    {"_mbctolower", "tolower"},
        {"_mbctoupper", "toupper"},  {"_ismbcspace", "isspace"}, {"_ismbcdigit", "isdigit"}, {"_ismbcalpha", "isalpha"},
        {"_ismbcalnum", "isalnum"},  {"_ismbcupper", "isupper"}, {"_ismbclower", "islower"}, {"_ismbcpunct", "ispunct"},
        {"_ismbcprint", "isprint"}};
    for (const auto &[name, of] : kSame)
        alias(name, of);
    for (const char *name :
         {"_ismbblead", "_ismbbtrail", "_ismbslead", "_ismbstrail", "isleadbyte", "_setmbcp", "_getmbcp"})
        provideCdecl(name, [](Cpu &) { return 0u; });
    provideCdecl("_mbsinc", [](Cpu &cpu) { return cpu.arg(0) + 1; });
    provideCdecl("_mbsdec", [](Cpu &cpu) { return cpu.arg(1) > cpu.arg(0) ? cpu.arg(1) - 1 : 0; });
    provideCdecl("_mbsninc", [this](Cpu &cpu) {
        return cpu.arg(0) + uint32_t(std::min<size_t>(s->length(cpu.arg(0)), cpu.arg(1)));
    });
    provideCdecl("_mbsnextc", [](Cpu &cpu) { return uint32_t(cpu.read8(cpu.arg(0))); });
    provideCdecl("_mbclen", [](Cpu &) { return 1u; });
    provideCdecl("mblen", [](Cpu &cpu) { return cpu.arg(0) && cpu.arg(1) && cpu.read8(cpu.arg(0)) ? 1u : 0u; });
}

// UTF-16. A character is one unit, and only ASCII has cases and classes,
// as in the "C" locale.

void Crt7::addWideText() {
    const auto unit = [](Cpu &cpu, int slot) { return int(cpu.arg(slot) & 0xffff); };
    const auto is = [this, unit](const char *name, uint16_t mask) {
        provideCdecl(name, [mask, unit](Cpu &cpu) { return uint32_t(characterClass(unit(cpu, 0)) & mask); });
    };
    is("iswalpha", kAlpha);
    is("iswupper", 0x01);
    is("iswlower", 0x02);
    is("iswdigit", 0x04);
    is("iswxdigit", 0x80);
    is("iswspace", 0x08);
    is("iswpunct", 0x10);
    is("iswalnum", kAlpha | 0x04);
    is("iswprint", kGraph | 0x40);
    is("iswgraph", kGraph);
    is("iswcntrl", 0x20);
    provideCdecl("iswascii", [unit](Cpu &cpu) { return unit(cpu, 0) < 128 ? 1u : 0u; });
    provideCdecl("iswctype", [unit](Cpu &cpu) { return uint32_t(characterClass(unit(cpu, 0))) & cpu.arg(1); });
    provideCdecl("towupper", [unit](Cpu &cpu) { return uint32_t(upperAscii(unit(cpu, 0))); });
    provideCdecl("towlower", [unit](Cpu &cpu) { return uint32_t(lowerAscii(unit(cpu, 0))); });

    provideCdecl("wcslen", [](Cpu &cpu) { return uint32_t(units(cpu, cpu.arg(0)).size()); });
    provideCdecl("wcscpy", [](Cpu &cpu) {
        putUnits(cpu, cpu.arg(0), units(cpu, cpu.arg(1)));
        return cpu.arg(0);
    });
    provideCdecl("wcscat", [](Cpu &cpu) {
        const std::u16string from = units(cpu, cpu.arg(1));
        putUnits(cpu, cpu.arg(0) + 2 * uint32_t(units(cpu, cpu.arg(0)).size()), from);
        return cpu.arg(0);
    });
    provideCdecl("wcsncpy", [](Cpu &cpu) { // pads with NULs, doesn't end a full copy
        const std::u16string from = units(cpu, cpu.arg(1));
        for (uint32_t i = 0; i < cpu.arg(2); ++i)
            cpu.write16(cpu.arg(0) + 2 * i, i < from.size() ? uint16_t(from[i]) : 0);
        return cpu.arg(0);
    });
    provideCdecl("wcsncat", [](Cpu &cpu) {
        const std::u16string from = units(cpu, cpu.arg(1)).substr(0, cpu.arg(2));
        putUnits(cpu, cpu.arg(0) + 2 * uint32_t(units(cpu, cpu.arg(0)).size()), from);
        return cpu.arg(0);
    });
    const auto compare = [](Cpu &cpu, uint32_t n, bool fold) {
        for (uint32_t i = 0; i < n; ++i) {
            int a = cpu.read16(cpu.arg(0) + 2 * i);
            int b = cpu.read16(cpu.arg(1) + 2 * i);
            if (fold)
                a = lowerAscii(a), b = lowerAscii(b);
            if (a != b)
                return uint32_t(a < b ? -1 : 1);
            if (!a)
                break;
        }
        return 0u;
    };
    for (const char *name : {"wcscmp", "wcscoll"})
        provideCdecl(name, [compare](Cpu &cpu) { return compare(cpu, UINT32_MAX, false); });
    for (const char *name : {"_wcsicmp", "_wcsicoll"})
        provideCdecl(name, [compare](Cpu &cpu) { return compare(cpu, UINT32_MAX, true); });
    provideCdecl("wcsncmp", [compare](Cpu &cpu) { return compare(cpu, cpu.arg(2), false); });
    provideCdecl("_wcsnicmp", [compare](Cpu &cpu) { return compare(cpu, cpu.arg(2), true); });
    // Searches: where in the first string, or 0.
    const auto place = [](Cpu &cpu, size_t at) {
        return at == std::u16string::npos ? 0u : cpu.arg(0) + 2 * uint32_t(at);
    };
    provideCdecl("wcschr",
                 [place](Cpu &cpu) { return place(cpu, (units(cpu, cpu.arg(0)) + u'\0').find(char16_t(cpu.arg(1)))); });
    provideCdecl("wcsrchr", [place](Cpu &cpu) {
        return place(cpu, (units(cpu, cpu.arg(0)) + u'\0').rfind(char16_t(cpu.arg(1))));
    });
    provideCdecl("wcsstr",
                 [place](Cpu &cpu) { return place(cpu, units(cpu, cpu.arg(0)).find(units(cpu, cpu.arg(1)))); });
    provideCdecl("wcspbrk", [place](Cpu &cpu) {
        return place(cpu, units(cpu, cpu.arg(0)).find_first_of(units(cpu, cpu.arg(1))));
    });
    provideCdecl("wcsspn", [](Cpu &cpu) {
        const std::u16string in = units(cpu, cpu.arg(0));
        return uint32_t(std::min(in.find_first_not_of(units(cpu, cpu.arg(1))), in.size()));
    });
    provideCdecl("wcscspn", [](Cpu &cpu) {
        const std::u16string in = units(cpu, cpu.arg(0));
        return uint32_t(std::min(in.find_first_of(units(cpu, cpu.arg(1))), in.size()));
    });
    provideCdecl("wcstok", [this](Cpu &cpu) {
        uint32_t at = cpu.arg(0) ? cpu.arg(0) : wtokNext;
        const std::u16string delimiters = units(cpu, cpu.arg(1));
        const auto ends = [&](uint32_t i) { return delimiters.find(char16_t(cpu.read16(i))) != std::u16string::npos; };
        wtokNext = 0;
        while (at && cpu.read16(at) && ends(at))
            at += 2;
        if (!at || !cpu.read16(at))
            return 0u;
        uint32_t end = at;
        while (cpu.read16(end) && !ends(end))
            end += 2;
        if (cpu.read16(end)) {
            cpu.write16(end, 0);
            wtokNext = end + 2;
        }
        return at;
    });
    provideCdecl("_wcsdup", [this](Cpu &cpu) {
        if (!cpu.arg(0))
            return 0u;
        const std::u16string from = units(cpu, cpu.arg(0));
        const uint32_t copy = s->alloc(uint32_t(2 * from.size() + 2));
        putUnits(cpu, copy, from);
        return copy;
    });
    const auto change = [this](const char *name, int (*fn)(int)) {
        provideCdecl(name, [fn](Cpu &cpu) {
            for (uint32_t at = cpu.arg(0); cpu.read16(at); at += 2)
                cpu.write16(at, uint16_t(fn(cpu.read16(at))));
            return cpu.arg(0);
        });
    };
    change("_wcslwr", lowerAscii);
    change("_wcsupr", upperAscii);
    provideCdecl("_wcsrev", [](Cpu &cpu) {
        std::u16string from = units(cpu, cpu.arg(0));
        std::reverse(from.begin(), from.end());
        putUnits(cpu, cpu.arg(0), from);
        return cpu.arg(0);
    });

    // Numbers.
    for (const char *name : {"_wtoi", "_wtol"})
        provideCdecl(name, [](Cpu &cpu) {
            return uint32_t(int32_t(std::strtol(digits(cpu, cpu.arg(0)).c_str(), nullptr, 10)));
        });
    large("_wtoi64", [](Cpu &cpu) { return uint64_t(std::strtoll(digits(cpu, cpu.arg(0)).c_str(), nullptr, 10)); });
    real("_wtof", [](Cpu &cpu) { return std::strtod(digits(cpu, cpu.arg(0)).c_str(), nullptr); });
    const auto parsed = [](Cpu &cpu, const std::string &from, const char *end) {
        if (cpu.arg(1))
            cpu.write32(cpu.arg(1), cpu.arg(0) + 2 * uint32_t(end - from.c_str()));
    };
    real("wcstod", [parsed](Cpu &cpu) {
        const std::string from = digits(cpu, cpu.arg(0));
        char *end = nullptr;
        const double v = std::strtod(from.c_str(), &end);
        parsed(cpu, from, end);
        return v;
    });
    provideCdecl("wcstol", [parsed](Cpu &cpu) {
        const std::string from = digits(cpu, cpu.arg(0));
        char *end = nullptr;
        const long long v = std::strtoll(from.c_str(), &end, int(cpu.arg(2)));
        parsed(cpu, from, end);
        return uint32_t(int32_t(std::clamp<long long>(v, INT32_MIN, INT32_MAX)));
    });
    provideCdecl("wcstoul", [parsed](Cpu &cpu) {
        const std::string from = digits(cpu, cpu.arg(0));
        char *end = nullptr;
        const unsigned long long v = std::strtoull(from.c_str(), &end, int(cpu.arg(2)));
        parsed(cpu, from, end);
        return uint32_t(v);
    });
    const auto write = [](Cpu &cpu, uint32_t to, const std::string &from) {
        writeWide(cpu, to, from, uint32_t(from.size() + 1));
        return to;
    };
    for (const char *name : {"_itow", "_ltow"})
        provideCdecl(name, [write](Cpu &cpu) {
            // A negative number has its sign in base 10 alone.
            const bool isSigned = cpu.arg(2) == 10;
            const uint64_t v = isSigned ? uint64_t(int64_t(int32_t(cpu.arg(0)))) : cpu.arg(0);
            return write(cpu, cpu.arg(1), inRadix(v, cpu.arg(2), isSigned));
        });
    provideCdecl("_ultow",
                 [write](Cpu &cpu) { return write(cpu, cpu.arg(1), inRadix(cpu.arg(0), cpu.arg(2), false)); });
    for (const bool isSigned : {true, false})
        provideCdecl(isSigned ? "_i64tow" : "_ui64tow", [write, isSigned](Cpu &cpu) {
            return write(cpu, cpu.arg(2), inRadix(uint64_t(cpu.arg(1)) << 32 | cpu.arg(0), cpu.arg(3), isSigned));
        });

    // To and from bytes. In the "C" locale a byte is the unit of its number,
    // and a unit above 255 has no byte.
    provideCdecl("mbstowcs", [this](Cpu &cpu) {
        const std::string from = s->str(cpu.arg(1));
        if (!cpu.arg(0))
            return uint32_t(from.size());
        for (uint32_t i = 0; i < std::min<size_t>(from.size() + 1, cpu.arg(2)); ++i)
            cpu.write16(cpu.arg(0) + 2 * i, i < from.size() ? uint8_t(from[i]) : 0);
        return uint32_t(std::min<size_t>(from.size(), cpu.arg(2)));
    });
    provideCdecl("wcstombs", [this](Cpu &cpu) {
        const std::u16string from = units(cpu, cpu.arg(1));
        const size_t taken = cpu.arg(0) ? std::min<size_t>(from.size(), cpu.arg(2)) : from.size();
        if (std::any_of(from.begin(), from.begin() + std::ptrdiff_t(taken), [](char16_t u) { return u > 255; })) {
            s->setErrno(42); // EILSEQ
            return 0xffffffffu;
        }
        for (uint32_t i = 0; cpu.arg(0) && i < std::min<size_t>(from.size() + 1, cpu.arg(2)); ++i)
            cpu.write8(cpu.arg(0) + i, i < from.size() ? uint8_t(from[i]) : 0);
        return uint32_t(taken);
    });
    provideCdecl("mbtowc", [](Cpu &cpu) {
        if (!cpu.arg(1) || !cpu.arg(2))
            return 0u;
        const uint8_t byte = cpu.read8(cpu.arg(1));
        if (cpu.arg(0))
            cpu.write16(cpu.arg(0), byte);
        return byte ? 1u : 0u;
    });
    provideCdecl("wctomb", [unit](Cpu &cpu) {
        if (!cpu.arg(0))
            return 0u;
        if (unit(cpu, 1) > 255)
            return 0xffffffffu;
        cpu.write8(cpu.arg(0), uint8_t(unit(cpu, 1)));
        return 1u;
    });

    // Formatted text. swprintf has no size, as before the C standard's.
    const auto format = [this](uint32_t from, uint32_t args) {
        return formatWideArguments(p, wideString(c, from, 0x8000), args, true);
    };
    const auto bounded = [](Cpu &cpu, const std::string &out) {
        const uint32_t size = cpu.arg(1);
        if (out.size() < size) {
            writeWide(cpu, cpu.arg(0), out, size);
            return uint32_t(out.size());
        }
        for (uint32_t i = 0; i < size; ++i)
            cpu.write16(cpu.arg(0) + 2 * i, text::fromWindows1252(uint8_t(out[i])));
        return out.size() == size ? size : 0xffffffffu;
    };
    const auto swprintf = [format, write](Cpu &cpu) {
        const std::string out = format(cpu.arg(1), argsAfter(cpu, 2));
        write(cpu, cpu.arg(0), out);
        return uint32_t(out.size());
    };
    const auto vswprintf = [format, write](Cpu &cpu) {
        const std::string out = format(cpu.arg(1), cpu.arg(2));
        write(cpu, cpu.arg(0), out);
        return uint32_t(out.size());
    };
    provideCdecl("swprintf", swprintf);
    // swscanf(text, format, ...): sscanf's conversions on the text in code
    // page 1252, as the other wide functions take it.
    provideCdecl("swscanf", [this](Cpu &cpu) {
        return uint32_t(scanFormat(cpu, wideString(c, cpu.arg(0), 0x8000), wideString(c, cpu.arg(1), 0x8000),
                                   argsAfter(cpu, 2), nullptr, true));
    });
    provideCdecl("vswprintf", vswprintf);
    provideCdecl("_snwprintf",
                 [format, bounded](Cpu &cpu) { return bounded(cpu, format(cpu.arg(2), argsAfter(cpu, 3))); });
    provideCdecl("_vsnwprintf", [format, bounded](Cpu &cpu) { return bounded(cpu, format(cpu.arg(2), cpu.arg(3))); });
    // C++'s overloads with a size, for wchar_t as a type and as a number.
    for (const char *name : {"?swprintf@@YAHPA_WIPB_WZZ", "?swprintf@@YAHPAGIPBGZZ"})
        alias(name, "_snwprintf");
    for (const char *name : {"?vswprintf@@YAHPA_WIPB_WPAD@Z", "?vswprintf@@YAHPAGIPBGPAD@Z"})
        alias(name, "_vsnwprintf");
    provideCdecl("_scwprintf", [format](Cpu &cpu) { return uint32_t(format(cpu.arg(0), argsAfter(cpu, 1)).size()); });
    provideCdecl("_vscwprintf", [format](Cpu &cpu) { return uint32_t(format(cpu.arg(0), cpu.arg(1)).size()); });
}

} // namespace reluva::x86
