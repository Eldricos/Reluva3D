// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/resource_type.h"

#include <array>
#include <charconv>
#include <cstring>

namespace reluva::odyssey {

namespace {

// In the order the program fills its table (0x5e3900 to 0x5e42f0), which
// pairs 0xffff with "" after these. Its lookups take the first match.
constexpr std::array<ResourceType, 86> kTypes = {{
    {0, "res"},    {1, "bmp"},    {2, "mve"},    {3, "tga"},    {4, "wav"},    {7, "ini"},    {10, "txt"},
    {2022, "txi"}, {9999, "key"}, {9998, "bif"}, {9997, "erf"}, {2000, "plh"}, {2001, "tex"}, {2002, "mdl"},
    {2007, "lua"}, {2003, "thg"}, {2008, "slt"}, {2009, "nss"}, {2010, "ncs"}, {2011, "mod"}, {2012, "are"},
    {2013, "set"}, {2014, "ifo"}, {2015, "bic"}, {2016, "wok"}, {6, "plt"},    {2005, "fnt"}, {2017, "2da"},
    {2018, "tlk"}, {8, "mp3"},    {9, "mpg"},    {2024, "bti"}, {2025, "uti"}, {2026, "btc"}, {2027, "utc"},
    {2031, "btt"}, {2032, "utt"}, {2023, "git"}, {2029, "dlg"}, {2030, "itp"}, {2033, "dds"}, {2034, "bts"},
    {2035, "uts"}, {2036, "ltr"}, {2037, "gff"}, {2038, "fac"}, {2039, "bte"}, {2040, "ute"}, {2041, "btd"},
    {2042, "utd"}, {2043, "btp"}, {2044, "utp"}, {2045, "dft"}, {2046, "gic"}, {2047, "gui"}, {2048, "css"},
    {2049, "ccs"}, {2050, "btm"}, {2051, "utm"}, {2052, "dwk"}, {2053, "pwk"}, {2054, "btg"}, {2055, "utg"},
    {2056, "jrl"}, {2057, "sav"}, {2058, "utw"}, {2059, "4pc"}, {2060, "ssf"}, {2061, "hak"}, {3000, "lyt"},
    {3001, "vis"}, {3002, "rim"}, {11, "wma"},   {3003, "pth"}, {3005, "BWM"}, {12, "wmv"},   {3004, "lip"},
    {2062, "nwm"}, {2063, "bik"}, {3006, "txb"}, {3007, "tpc"}, {3008, "mdx"}, {3009, "rsv"}, {3010, "sig"},
    {13, "xmv"},   {3011, "XBX"},
}};

char lowerAscii(char c) {
    return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
}

// As the program compares extensions (0x5e3020): only A to Z fold.
bool sameIgnoringCase(std::string_view a, std::string_view b) {
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (lowerAscii(a[i]) != lowerAscii(b[i]))
            return false;
    return true;
}

// A type's number written as its extension: decimal digits, up to 65535.
bool parseNumber(std::string_view s, uint16_t &out) {
    if (s.empty() || s.size() > 5)
        return false;
    uint32_t value = 0;
    const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), value);
    if (ec != std::errc() || end != s.data() + s.size() || value > 0xffff)
        return false;
    out = uint16_t(value);
    return true;
}

} // namespace

std::span<const ResourceType> resourceTypes() {
    return kTypes;
}

std::string_view resourceExtension(uint16_t type) {
    for (const ResourceType &t : kTypes)
        if (t.number == type)
            return t.extension;
    return {};
}

uint16_t resourceTypeOf(std::string_view extension) {
    for (const ResourceType &t : kTypes)
        if (sameIgnoringCase(t.extension, extension))
            return t.number;
    uint16_t number = 0;
    return parseNumber(extension, number) ? number : kResourceTypeNone;
}

std::string resourceName(std::string_view resref, uint16_t type) {
    std::string name(resref);
    name += '.';
    const std::string_view ext = resourceExtension(type);
    if (ext.empty())
        name += std::to_string(type);
    else
        name += ext;
    return name;
}

bool parseResourceName(std::string_view name, std::string &resref, uint16_t &type) {
    const size_t dot = name.rfind('.');
    if (dot == std::string_view::npos || dot == 0)
        return false;
    const std::string_view ext = name.substr(dot + 1);
    uint16_t number = resourceTypeOf(ext);
    // 65535 written out is the one way to name kResourceTypeNone.
    if (number == kResourceTypeNone && !parseNumber(ext, number))
        return false;
    resref.assign(name.substr(0, dot));
    type = number;
    return true;
}

std::string resourceKey(std::string_view resref, uint16_t type) {
    std::string key;
    key.reserve(resref.size() + 3);
    for (char c : resref)
        key.push_back(lowerAscii(c));
    // A NUL can't be in a resref, so the type can't run into it.
    key.push_back('\0');
    key.push_back(char(type & 0xff));
    key.push_back(char(type >> 8));
    return key;
}

std::string readResRef(const uint8_t *p) {
    const char *s = reinterpret_cast<const char *>(p);
    return std::string(s, strnlen(s, kResRefSize));
}

} // namespace reluva::odyssey
