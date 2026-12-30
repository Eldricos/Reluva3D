// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/wide_text.h"
#include "emulation/x86/format.h"

#include "common/text.h"

#include <algorithm>
#include <cstring>

namespace reluva::x86 {

std::string wideString(const Cpu &cpu, uint32_t address, size_t max) {
    std::string out;
    for (uint32_t at = address; out.size() < max && cpu.valid(at, 2); at += 2) {
        const uint16_t unit = cpu.read16(at);
        if (!unit)
            break;
        out.push_back(char(text::toWindows1252(unit)));
    }
    return out;
}

bool writeWide(Cpu &cpu, uint32_t address, std::string_view text, uint32_t size) {
    const uint32_t count = uint32_t(std::min<size_t>(text.size(), size ? size - 1 : 0));
    if (!size || !cpu.valid(address, 2 * (count + 1)))
        return false;
    for (uint32_t i = 0; i < count; ++i)
        cpu.write16(address + 2 * i, text::fromWindows1252(uint8_t(text[i])));
    cpu.write16(address + 2 * count, 0);
    return true;
}

std::string wideUtf8(const Cpu &cpu, uint32_t address, size_t max) {
    std::vector<uint16_t> units;
    for (uint32_t at = address; units.size() < max && cpu.valid(at, 2); at += 2) {
        const uint16_t unit = cpu.read16(at);
        if (!unit)
            break;
        units.push_back(unit);
    }
    return text::utf16leToUtf8(units.data(), units.size());
}

bool inWindows1252(std::string_view text) {
    for (size_t i = 0; i < text.size();) {
        const uint32_t cp = text::nextUtf8(text, i);
        if (cp != '?' && text::toWindows1252(cp) == '?')
            return false;
    }
    return true;
}

std::string toWindows1252(std::string_view text) {
    std::string out;
    for (size_t i = 0; i < text.size();)
        out.push_back(char(text::toWindows1252(text::nextUtf8(text, i))));
    return out;
}

namespace {

// A code point's UTF-16: one unit, or a surrogate pair.
int unitsOf(uint32_t cp, uint16_t (&out)[2]) {
    if (cp < 0x10000) {
        out[0] = uint16_t(cp);
        return 1;
    }
    cp -= 0x10000;
    out[0] = uint16_t(0xd800 | cp >> 10);
    out[1] = uint16_t(0xdc00 | (cp & 0x3ff));
    return 2;
}

} // namespace

int writeWideUtf8(Cpu &cpu, uint32_t address, std::string_view text, uint32_t size) {
    if (!size || !cpu.valid(address, 2))
        return -1;
    uint32_t n = 0;
    for (size_t i = 0; i < text.size();) {
        uint16_t units[2];
        const int count = unitsOf(text::nextUtf8(text, i), units);
        if (n + uint32_t(count) > size - 1 || !cpu.valid(address + 2 * n, 2 * uint32_t(count) + 2))
            break;
        for (int k = 0; k < count; ++k)
            cpu.write16(address + 2 * n++, units[k]);
    }
    cpu.write16(address + 2 * n, 0);
    return int(n);
}

size_t wideLength(std::string_view text) {
    size_t n = 0;
    for (size_t i = 0; i < text.size();)
        n += text::nextUtf8(text, i) < 0x10000 ? 1 : 2;
    return n;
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
            words.push_back(given ? text::toWindows1252(next() & 0xffff) : next() & 0xff);
            conversion = 'c';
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
