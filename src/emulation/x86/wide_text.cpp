// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/wide_text.h"
#include "emulation/x86/format.h"

#include "common/code_page.h"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace reluva::x86 {

std::string wideString(const Cpu &cpu, uint32_t address, size_t max) {
    std::u16string units;
    for (uint32_t at = address; units.size() < max && cpu.valid(at, 2); at += 2) {
        const uint16_t unit = cpu.read16(at);
        if (!unit)
            break;
        units.push_back(char16_t(unit));
    }
    return narrowText(cpu, units);
}

std::u16string wideUnits(const Cpu &cpu, std::string_view text) {
    std::u16string units;
    units.reserve(text.size());
    for (size_t i = 0; i < text.size();)
        units.push_back(char16_t(text::nextCharacter(cpu.codePage, text, i)));
    return units;
}

std::string narrowText(const Cpu &cpu, std::u16string_view units) {
    std::string out;
    out.reserve(units.size());
    for (const char16_t unit : units) {
        const uint16_t code = text::codeOf(cpu.codePage, unit).value_or('?');
        if (code > 0xff)
            out.push_back(char(code >> 8));
        out.push_back(char(code));
    }
    return out;
}

bool writeWide(Cpu &cpu, uint32_t address, std::string_view text, uint32_t size) {
    const std::u16string units = wideUnits(cpu, text);
    const uint32_t count = uint32_t(std::min<size_t>(units.size(), size ? size - 1 : 0));
    if (!size || !cpu.valid(address, 2 * (count + 1)))
        return false;
    for (uint32_t i = 0; i < count; ++i)
        cpu.write16(address + 2 * i, units[i]);
    cpu.write16(address + 2 * count, 0);
    return true;
}

uint16_t asciiType(uint32_t ch) {
    if (ch > 0x7f)
        return 0;
    const int i = int(ch);
    uint16_t t = 0;
    if (std::isupper(i))
        t |= 0x1 | 0x100;
    if (std::islower(i))
        t |= 0x2 | 0x100;
    if (std::isdigit(i))
        t |= 0x4;
    if (std::isspace(i))
        t |= 0x8;
    if (std::ispunct(i))
        t |= 0x10;
    if (std::iscntrl(i))
        t |= 0x20;
    if (i == ' ' || i == '\t')
        t |= 0x40;
    if (std::isxdigit(i))
        t |= 0x80;
    return t;
}

uint32_t narrowRoom(const Cpu &cpu, uint32_t characters) {
    return cpu.codePage == text::CodePage::kWestern ? characters : 2 * characters;
}

std::string formatWideArguments(Win32Process &process, std::string format, uint32_t args, bool wide) {
    Cpu &c = process.cpu();
    Scratch scratch(process);
    std::vector<uint32_t> words;
    const auto next = [&] { return c.read32(args + 4 * uint32_t(words.size())); };
    for (size_t i = 0; i < format.size(); ++i) {
        if (format[i] != '%')
            continue;
        size_t at = i + 1;
        char size = 0;
        while (at < format.size() && std::strchr("-+ #0123456789.*hlLwI", format[at])) {
            if (format[at] == '*')
                words.push_back(next());
            if (format.compare(at, 3, "I64") == 0) {
                size = '6';
                at += 3;
                continue;
            }
            if (format.compare(at, 2, "ll") == 0) {
                size = '6';
                at += 2;
                continue;
            }
            if (format[at] == 'w')
                format[at] = 'l';
            if (std::strchr("hlL", format[at]))
                size = format[at];
            ++at;
        }
        if (at >= format.size())
            break;
        char &conversion = format[at];
        const char kind = conversion;
        const bool given = size == 'l' || (size != 'h' && (std::strchr("sc", kind) != nullptr) == wide);
        if (kind == 's' || kind == 'S') {
            const uint32_t text = next();
            words.push_back(given && text ? scratch.text(wideString(c, text)) : text);
            conversion = 's';
        } else if (kind == 'c' || kind == 'C') {
            const uint32_t character = next();
            const std::string text = given ? narrowText(c, std::u16string(1, char16_t(character))) : std::string();
            // A character of two bytes goes in as a string.
            words.push_back(text.size() > 1 ? scratch.text(text) : given ? uint8_t(text[0]) : character & 0xff);
            conversion = text.size() > 1 ? 's' : 'c';
        } else if (kind != '%') {
            words.push_back(next());
            if (size == '6' || std::strchr("eEfFgG", kind))
                words.push_back(next());
        }
        i = at;
    }
    const uint32_t list = scratch.block(uint32_t(4 * words.size()));
    for (size_t i = 0; i < words.size(); ++i)
        c.write32(list + 4 * uint32_t(i), words[i]);
    return formatPrintf(c, scratch.text(format), list);
}

Scratch::~Scratch() {
    for (const uint32_t block : _blocks)
        _process.memory().free(block);
}

uint32_t Scratch::block(uint32_t size) {
    const uint32_t address = _process.memory().alloc(std::max(size, 1u));
    if (address) {
        _blocks.push_back(address);
        for (uint32_t i = 0; i < size; ++i)
            _process.cpu().write8(address + i, 0);
    }
    return address;
}

uint32_t Scratch::text(std::string_view s) {
    const uint32_t address = block(uint32_t(s.size() + 1));
    if (address)
        _process.cpu().writeString(address, s, uint32_t(s.size() + 1));
    return address;
}

} // namespace reluva::x86
