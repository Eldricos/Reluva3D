// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A Japanese PC (Win32Process::setLanguage): the calls for text whose
// answers a Western PC's (win32.cpp, win32_xp_user.cpp) would get wrong,
// because a character may take two bytes and more letters have cases. The
// rest go by the code page themselves. docs/common/x86/windows.md

#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"

#include "common/code_page.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace reluva::x86 {

namespace {

constexpr uint32_t kErrorInvalidParameter = 87;
constexpr uint32_t kErrorInsufficientBuffer = 122;
constexpr uint32_t kErrorInvalidFlags = 1004;
constexpr uint32_t kErrorNoTranslation = 1113; // ERROR_NO_UNICODE_TRANSLATION
constexpr uint32_t kNone = 0xfffd;             // what nextCharacter() has for bytes that stand for nothing
// What Windows gives for those bytes: a middle dot (bestfit932.txt's CPINFO line).
constexpr uint16_t kDefaultUnit = 0x30fb;
constexpr uint32_t kLongest = 1u << 20; // text without a length, in case its NUL is missing

// A code page as calls name it: its number, or the PC's own as 0 (CP_ACP),
// 1 (CP_OEMCP) or 3 (CP_THREAD_ACP). None for those that aren't here.
std::optional<text::CodePage> pageOf(uint32_t number) {
    switch (number) {
    case 0:
    case 1:
    case 3:
    case 932:
        return text::CodePage::kJapanese;
    case 1252:
        return text::CodePage::kWestern;
    default:
        return std::nullopt;
    }
}

// The text of a call that takes its length, with its NUL where that's
// negative.
std::string narrowOf(const Cpu &c, uint32_t address, uint32_t length) {
    if (int32_t(length) < 0)
        return c.string(address, kLongest) + '\0';
    return c.valid(address, length) ? std::string(reinterpret_cast<const char *>(c.bytes() + address), length)
                                    : std::string();
}

std::u16string wideOf(const Cpu &c, uint32_t address, uint32_t length) {
    std::u16string out;
    const bool toNul = int32_t(length) < 0;
    for (uint32_t i = 0; i < (toNul ? kLongest : length) && c.valid(address + 2 * i, 2); ++i) {
        out.push_back(char16_t(c.read16(address + 2 * i)));
        if (toNul && !out.back())
            break;
    }
    return out;
}

// Gives a call's answer, narrow or UTF-16, in the room it has; with no room
// at all, just how long it is.
template<typename Text>
uint32_t giveText(Win32Process &process, const Text &text, uint32_t out, uint32_t room) {
    Cpu &c = process.cpu();
    constexpr uint32_t kUnit = sizeof(typename Text::value_type);
    const uint32_t length = uint32_t(text.size());
    if (!room)
        return length;
    if (length > room || !c.valid(out, uint64_t(length) * kUnit)) {
        process.setLastError(kErrorInsufficientBuffer);
        return 0;
    }
    for (uint32_t i = 0; i < length; ++i)
        kUnit == 2 ? c.write16(out + 2 * i, uint16_t(text[i])) : c.write8(out + i, uint8_t(text[i]));
    return length;
}

// GetStringType's CT_CTYPE1 flags. Kana and kanji are letters without case,
// as Microsoft says; the others by what Unicode calls them.
uint16_t characterType(uint32_t codePoint) {
    enum : uint16_t { kUpper = 0x1, kLower = 0x2, kDigit = 0x4, kSpace = 0x8, kPunctuation = 0x10, kBlank = 0x40 };
    constexpr uint16_t kLetter = 0x100;
    if (codePoint < 0x80)
        return asciiType(codePoint);
    if (codePoint == 0x3000) // the full-width space
        return kSpace | kBlank;
    if (codePoint >= 0xff10 && codePoint <= 0xff19) // full-width digits
        return kDigit;
    if (text::lowerCase(codePoint) != codePoint)
        return kLetter | kUpper;
    if (text::upperCase(codePoint) != codePoint)
        return kLetter | kLower;
    constexpr std::array<std::array<uint32_t, 2>, 8> kLetters = {{{0x3005, 0x3007},   // 々, 〆 and 〇
                                                                  {0x3041, 0x3096},   // hiragana
                                                                  {0x309d, 0x309e},   // its repeat marks
                                                                  {0x30a1, 0x30fa},   // katakana
                                                                  {0x30fc, 0x30fe},   // its long vowel and repeat marks
                                                                  {0x4e00, 0x9fff},   // kanji
                                                                  {0xf929, 0xfa2d},   // IBM's kanji
                                                                  {0xff66, 0xff9f}}}; // half-width katakana
    for (const auto &[first, last] : kLetters)
        if (codePoint >= first && codePoint <= last)
            return kLetter;
    const bool isUserDefined = codePoint >= 0xe000 && codePoint <= 0xf8ff;
    return isUserDefined || codePoint < 0xa0 ? 0 : kPunctuation;
}

uint32_t changeCase(uint32_t codePoint, bool toUpper) {
    return toUpper ? text::upperCase(codePoint) : text::lowerCase(codePoint);
}

// Changes the case of `length` units of the program's text where it is: a
// letter's two cases take as many bytes.
void changeCaseAt(Cpu &c, uint32_t address, uint32_t length, bool wide, bool toUpper) {
    if (wide) {
        for (uint32_t i = 0; i < length; ++i)
            c.write16(address + 2 * i, uint16_t(changeCase(c.read16(address + 2 * i), toUpper)));
        return;
    }
    const std::string text = narrowOf(c, address, length);
    for (size_t i = 0; i < text.size();) {
        const uint32_t at = address + uint32_t(i);
        const uint32_t codePoint = text::nextCharacter(c.codePage, text, i);
        const uint32_t changed = changeCase(codePoint, toUpper);
        if (changed == codePoint)
            continue;
        const uint16_t code = text::codeOf(c.codePage, changed).value_or(0);
        if (code > 0xff) {
            c.write8(at, uint8_t(code >> 8));
            c.write8(at + 1, uint8_t(code));
        } else {
            c.write8(at, uint8_t(code));
        }
    }
}

std::u32string foldedText(const Cpu &c, std::string_view text) {
    std::u32string out;
    for (size_t i = 0; i < text.size();)
        out.push_back(char32_t(text::lowerCase(text::nextCharacter(c.codePage, text, i))));
    return out;
}

// CharNext and CharPrev, for any code page.
uint32_t nextOf(const Cpu &c, text::CodePage page, uint32_t at) {
    const std::string character = c.string(at, 2);
    return character.empty() ? at : at + uint32_t(text::characterBytes(page, character, 0));
}

// The byte before is a whole character or a second byte, by how many lead
// bytes stand in a row before it: one that isn't a lead byte always ends a
// character.
uint32_t previousOf(const Cpu &c, text::CodePage page, uint32_t start, uint32_t at) {
    if (at <= start)
        return start;
    uint32_t leads = 0;
    while (at - 1 - leads > start && text::isLeadByte(page, c.read8(at - 2 - leads)))
        ++leads;
    return at - 1 - leads % 2;
}

} // namespace

void Win32Process::setLanguage(Language language) {
    if (language != Language::kJapanese)
        return;
    _cpu.codePage = text::CodePage::kJapanese;
    // The installed locales: Japanese the system's, and English still there.
    const std::string locales = "HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Control\\Nls\\Locale";
    setRegistryString(locales, "", "00000411");
    setRegistryString(locales, "00000411", "1");
    addJapaneseCalls();
}

void Win32Process::addJapaneseCalls() {
    const char *k = "KERNEL32.dll";
    const char *u = "USER32.dll";

    for (const char *name : {"GetUserDefaultLCID", "GetSystemDefaultLCID", "GetThreadLocale", "GetUserDefaultLangID",
                             "GetSystemDefaultLangID", "GetUserDefaultUILanguage", "GetSystemDefaultUILanguage"})
        stdcall(k, name, 0, [this](Cpu &) { return localeId(); });

    // Code pages. The ANSI and the OEM one are the same.
    for (const char *name : {"GetACP", "GetOEMCP"})
        stdcall(k, name, 0, [](Cpu &) { return 932u; });
    stdcall(k, "IsValidCodePage", 1, [](Cpu &c) { return c.arg(0) > 3 && pageOf(c.arg(0)) ? 1u : 0u; });
    // GetCPInfo(page, CPINFO*): the most bytes a character takes, the
    // character for those lacking, and the lead bytes' ranges.
    stdcall(k, "GetCPInfo", 2, [this](Cpu &c) {
        const auto page = pageOf(c.arg(0));
        const uint32_t out = c.arg(1);
        if (!page || !c.valid(out, 20)) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        for (uint32_t i = 0; i < 20; i += 4)
            c.write32(out + i, 0);
        const bool isJapanese = *page == text::CodePage::kJapanese;
        c.write32(out, isJapanese ? 2 : 1);
        c.write8(out + 4, '?');
        if (isJapanese)
            c.write32(out + 6, 0xfce09f81); // 0x81 to 0x9f, 0xe0 to 0xfc
        return 1u;
    });
    stdcall(k, "IsDBCSLeadByteEx", 2, [](Cpu &c) {
        const auto page = pageOf(c.arg(0));
        return page && text::isLeadByte(*page, uint8_t(c.arg(1))) ? 1u : 0u;
    });

    // MultiByteToWideChar(page, flags, text, length, out, room)
    stdcall(k, "MultiByteToWideChar", 6, [this](Cpu &c) {
        constexpr uint32_t kRefuseInvalid = 8; // MB_ERR_INVALID_CHARS
        const auto page = pageOf(c.arg(0));
        const std::string from = narrowOf(c, c.arg(2), c.arg(3));
        if (!page || from.empty()) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        std::u16string units;
        for (size_t i = 0; i < from.size();) {
            const uint32_t codePoint = text::nextCharacter(*page, from, i);
            if (codePoint == kNone && (c.arg(1) & kRefuseInvalid)) {
                _lastError = kErrorNoTranslation;
                return 0u;
            }
            units.push_back(char16_t(codePoint == kNone ? kDefaultUnit : codePoint));
        }
        return giveText(*this, units, c.arg(4), c.arg(5));
    });
    // WideCharToMultiByte(page, flags, text, length, out, room, default, usedDefault)
    stdcall(k, "WideCharToMultiByte", 8, [this](Cpu &c) {
        const auto page = pageOf(c.arg(0));
        const std::u16string from = wideOf(c, c.arg(2), c.arg(3));
        if (!page || from.empty()) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        std::string otherwise = c.arg(6) ? c.string(c.arg(6), 2) : std::string("?");
        otherwise.resize(otherwise.empty() ? 1 : text::characterBytes(*page, otherwise, 0));
        std::string out;
        bool usedDefault = false;
        for (const char16_t unit : from) {
            const auto code = text::codeOf(*page, unit);
            if (!code) {
                out += otherwise;
                usedDefault = true;
                continue;
            }
            if (*code > 0xff)
                out.push_back(char(*code >> 8));
            out.push_back(char(*code));
        }
        if (c.arg(7))
            c.write32(c.arg(7), usedDefault ? 1 : 0);
        return giveText(*this, out, c.arg(4), c.arg(5));
    });

    // GetStringTypeA(locale, type, text, length, out), GetStringTypeW(type,
    // text, length, out): a word for each character, whichever the form.
    const auto stringType = [this](Cpu &c, uint32_t type, const std::u16string &units, uint32_t out) {
        if (type != 1 || !c.valid(out, 2 * uint64_t(units.size()))) { // CT_CTYPE1 only
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        for (uint32_t i = 0; i < units.size(); ++i)
            c.write16(out + 2 * i, characterType(units[i]));
        return 1u;
    };
    stdcall(k, "GetStringTypeA", 5, [stringType](Cpu &c) {
        return stringType(c, c.arg(1), wideUnits(c, narrowOf(c, c.arg(2), c.arg(3))), c.arg(4));
    });
    stdcall(k, "GetStringTypeW", 4,
            [stringType](Cpu &c) { return stringType(c, c.arg(0), wideOf(c, c.arg(1), c.arg(2)), c.arg(3)); });

    // LCMapString(locale, flags, text, length, out, room): case only.
    const auto mapped = [this](Cpu &c, std::u16string &units) {
        constexpr uint32_t kLowerCase = 0x100;
        constexpr uint32_t kUpperCase = 0x200;
        constexpr uint32_t kOthers = 0xf00c00; // sort keys, byte order, kana to kana, width
        const uint32_t flags = c.arg(1);
        if ((flags & kOthers) || units.empty()) {
            if (output && (flags & kOthers))
                output("LCMapString: only case is changed\n");
            _lastError = units.empty() ? kErrorInvalidParameter : kErrorInvalidFlags;
            return false;
        }
        if (flags & (kLowerCase | kUpperCase))
            for (char16_t &unit : units)
                unit = char16_t(changeCase(unit, !(flags & kLowerCase)));
        return true;
    };
    stdcall(k, "LCMapStringA", 6, [this, mapped](Cpu &c) {
        std::u16string units = wideUnits(c, narrowOf(c, c.arg(2), c.arg(3)));
        return mapped(c, units) ? giveText(*this, narrowText(c, units), c.arg(4), c.arg(5)) : 0u;
    });
    stdcall(k, "LCMapStringW", 6, [this, mapped](Cpu &c) {
        std::u16string units = wideOf(c, c.arg(2), c.arg(3));
        return mapped(c, units) ? giveText(*this, units, c.arg(4), c.arg(5)) : 0u;
    });

    // CompareString(locale, flags, text1, length1, text2, length2): by code
    // point, not in the order of a Japanese dictionary, and of the flags
    // only NORM_IGNORECASE.
    const auto compare = [this](Cpu &c, bool wide) {
        if (!c.arg(2) || !c.arg(4)) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        std::u16string texts[2];
        for (int i = 0; i < 2; ++i) {
            const uint32_t at = c.arg(2 + 2 * i);
            const uint32_t length = c.arg(3 + 2 * i);
            texts[i] = wide ? wideOf(c, at, length) : wideUnits(c, narrowOf(c, at, length));
            // A NUL ends text without a length: not part of it.
            if (int32_t(length) < 0 && !texts[i].empty() && !texts[i].back())
                texts[i].pop_back();
            if (c.arg(1) & 1)
                for (char16_t &unit : texts[i])
                    unit = char16_t(text::lowerCase(unit));
        }
        return texts[0] < texts[1] ? 1u : texts[1] < texts[0] ? 3u : 2u; // CSTR_LESS_THAN, _GREATER_THAN, _EQUAL
    };
    stdcall(k, "CompareStringA", 6, [compare](Cpu &c) { return compare(c, false); });
    stdcall(k, "CompareStringW", 6, [compare](Cpu &c) { return compare(c, true); });
    stdcall(k, "lstrcmpiA", 2, [](Cpu &c) {
        return uint32_t(foldedText(c, c.string(c.arg(0))).compare(foldedText(c, c.string(c.arg(1)))));
    });

    // Characters. CharLower and CharUpper take a string, or a character
    // where the pointer's high half is 0.
    for (const bool wide : {false, true})
        for (const bool toUpper : {false, true}) {
            const std::string name = toUpper ? "CharUpper" : "CharLower";
            const char *suffix = wide ? "W" : "A";
            stdcall(u, (name + suffix).c_str(), 1, [wide, toUpper](Cpu &c) {
                const uint32_t text = c.arg(0);
                if (text < 0x10000)
                    return wide || text < 0x80 ? changeCase(text, toUpper) : text;
                const size_t length = wide ? wideOf(c, text, 0xffffffffu).size() : c.string(text, kLongest).size();
                changeCaseAt(c, text, uint32_t(length), wide, toUpper);
                return text;
            });
            stdcall(u, (name + "Buff" + suffix).c_str(), 2, [wide, toUpper](Cpu &c) {
                if (!c.valid(c.arg(0), uint64_t(c.arg(1)) * (wide ? 2 : 1)))
                    return 0u;
                changeCaseAt(c, c.arg(0), c.arg(1), wide, toUpper);
                return c.arg(1);
            });
        }
    stdcall(u, "CharNextA", 1, [this](Cpu &c) { return nextOf(c, codePage(), c.arg(0)); });
    stdcall(u, "CharPrevA", 2, [this](Cpu &c) { return previousOf(c, codePage(), c.arg(0), c.arg(1)); });
    // CharNextExA(page, at, flags), CharPrevExA(page, start, at, flags)
    stdcall(u, "CharNextExA", 3,
            [](Cpu &c) { return nextOf(c, pageOf(c.arg(0) & 0xffff).value_or(text::CodePage::kWestern), c.arg(1)); });
    stdcall(u, "CharPrevExA", 4, [](Cpu &c) {
        return previousOf(c, pageOf(c.arg(0) & 0xffff).value_or(text::CodePage::kWestern), c.arg(1), c.arg(2));
    });
}

} // namespace reluva::x86
