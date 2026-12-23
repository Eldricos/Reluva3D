// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// KERNEL32's locale, the date and time a program is told (dateTime), the
// user's name, and VERSION.dll's reading of a file's version information,
// as Microsoft documents them. The locale is English (United States), code
// page 1252, as the C runtimes of the time ask it; the system's stand-ins
// (win32_system.cpp) say the rest of it.

#include "common/pe.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iterator>
#include <string>

namespace reluva::x86 {

namespace {

constexpr uint32_t kErrorInsufficientBuffer = 122;
constexpr uint32_t kErrorFileNotFound = 2;
constexpr uint32_t kErrorResourceTypeNotFound = 1813;
std::tm toTm(std::time_t t, bool local) {
    std::tm tm{};
#ifdef _WIN32
    local ? localtime_s(&tm, &t) : gmtime_s(&tm, &t);
#else
    local ? localtime_r(&t, &tm) : gmtime_r(&t, &tm);
#endif
    return tm;
}

// The minutes local time is behind universal time (TIME_ZONE_INFORMATION's Bias).
int32_t biasMinutes() {
    const std::time_t t = std::time(nullptr);
    std::tm utc = toTm(t, false);
    std::tm local = toTm(t, true);
    utc.tm_isdst = local.tm_isdst;
    return int32_t(std::difftime(std::mktime(&utc), std::mktime(&local)) / 60);
}

// A version resource's node (VS_VERSIONINFO and its children): its key,
// where its value is and how long, and its children's span.
struct VersionNode {
    std::u16string key;
    uint32_t value = 0;
    uint32_t valueLength = 0; // in bytes for binary values, in characters for text
    bool text = false;
    uint32_t children = 0;
    uint32_t end = 0;
};

VersionNode readNode(Cpu &c, uint32_t at) {
    VersionNode n;
    const uint16_t length = c.read16(at);
    n.valueLength = c.read16(at + 2);
    n.text = c.read16(at + 4) == 1;
    uint32_t p = at + 6;
    for (uint16_t ch; (ch = c.read16(p)) != 0; p += 2)
        n.key += char16_t(ch);
    p = (p + 2 + 3) & ~3u;
    n.value = p;
    p += n.text ? n.valueLength * 2 : n.valueLength;
    n.children = (p + 3) & ~3u;
    n.end = at + length;
    return n;
}

} // namespace

void Win32Process::addLocaleStandIns() {
    const char *k = "KERNEL32.dll";

    // The locale.
    for (const char *name : {"GetSystemDefaultLCID", "GetUserDefaultLCID", "GetThreadLocale"})
        stdcall(k, name, 0, [](Cpu &) { return 0x409u; });
    for (const char *name : {"GetSystemDefaultLangID", "GetUserDefaultLangID"})
        stdcall(k, name, 0, [](Cpu &) { return 0x409u; });
    // The user: GetUserNameA(buffer, size*), the size counting the zero.
    stdcall("ADVAPI32.dll", "GetUserNameA", 2, [this](Cpu &c) {
        static const std::string kName = "Player";
        const uint32_t needed = uint32_t(kName.size() + 1);
        if (c.read32(c.arg(1)) < needed) {
            c.write32(c.arg(1), needed);
            setLastError(kErrorInsufficientBuffer);
            return 0u;
        }
        c.writeString(c.arg(0), kName, needed);
        c.write32(c.arg(1), needed);
        return 1u;
    });

    // VERSION.dll: a file's version information, read from its resources
    // (type 16), as the file has it.
    const auto versionResource = [this](Cpu &c, uint32_t name, std::vector<uint8_t> &out) {
        const auto host = mapPath ? mapPath(fullPath(c.string(name)), false) : std::nullopt;
        std::ifstream in(host ? *host : std::filesystem::path(), std::ios::binary);
        if (!host || !in) {
            setLastError(kErrorFileNotFound);
            return false;
        }
        const std::vector<uint8_t> file((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        PeImage pe;
        if (parsePe(file, pe) || (out = findResource(pe, file, 16)).empty()) {
            setLastError(kErrorResourceTypeNotFound);
            return false;
        }
        return true;
    };
    // GetFileVersionInfoSizeA(name, handle*): room for the resource and its text as ANSI.
    stdcall("VERSION.dll", "GetFileVersionInfoSizeA", 2, [versionResource](Cpu &c) {
        std::vector<uint8_t> data;
        if (c.arg(1))
            c.write32(c.arg(1), 0);
        return versionResource(c, c.arg(0), data) ? uint32_t(data.size() * 2) : 0u;
    });
    // GetFileVersionInfoA(name, handle, size, buffer).
    stdcall("VERSION.dll", "GetFileVersionInfoA", 4, [versionResource](Cpu &c) {
        std::vector<uint8_t> data;
        if (!versionResource(c, c.arg(0), data))
            return 0u;
        const uint32_t n = std::min(uint32_t(data.size()), c.arg(2));
        if (!c.valid(c.arg(3), n))
            return 0u;
        std::memcpy(c.memory().data() + c.arg(3), data.data(), n);
        return 1u;
    });
    // VerQueryValueA(block, path, value*, length*): "\" is the fixed
    // information, "\StringFileInfo\<language>\<name>" a text (given as
    // ANSI, in the block's second half, as GetFileVersionInfoSizeA made
    // room for), "\VarFileInfo\Translation" the languages.
    stdcall("VERSION.dll", "VerQueryValueA", 4, [](Cpu &c) {
        const uint32_t block = c.arg(0);
        std::string path = c.string(c.arg(1));
        std::vector<std::u16string> parts;
        for (size_t i = 0; i < path.size();) {
            const size_t next = path.find('\\', i);
            const std::string part = path.substr(i, next == std::string::npos ? std::string::npos : next - i);
            if (!part.empty())
                parts.emplace_back(part.begin(), part.end());
            if (next == std::string::npos)
                break;
            i = next + 1;
        }
        VersionNode node = readNode(c, block);
        for (const std::u16string &part : parts) {
            bool found = false;
            for (uint32_t at = node.children; at + 6 <= node.end;) {
                const VersionNode child = readNode(c, at);
                if (child.end <= at)
                    break;
                std::u16string a = child.key;
                std::u16string b = part;
                for (auto *s : {&a, &b})
                    for (char16_t &ch : *s)
                        ch = ch < 0x80 ? char16_t(std::tolower(int(ch))) : ch;
                if (a == b) {
                    node = child;
                    found = true;
                    break;
                }
                at = (child.end + 3) & ~3u;
            }
            if (!found)
                return 0u;
        }
        if (!node.text) {
            c.write32(c.arg(2), node.value);
            c.write32(c.arg(3), node.valueLength);
            return 1u;
        }
        // The ANSI copy goes as far into the second half as the text is into the first.
        const uint32_t total = c.read16(block);
        const uint32_t ansi = block + total + (node.value - block) / 2;
        for (uint32_t i = 0; i < node.valueLength; ++i)
            c.write8(ansi + i, uint8_t(c.read16(node.value + 2 * i)));
        c.write32(c.arg(2), ansi);
        c.write32(c.arg(3), node.valueLength);
        return 1u;
    });
}

std::tm Win32Process::dateTimeNow(bool local) const {
    return toTm(std::time_t(dateTimeSeconds()), local && !dateTime);
}

int64_t Win32Process::dateTimeSeconds() const {
    return dateTime ? dateTime() : int64_t(std::time(nullptr));
}

int32_t Win32Process::timeZoneBias() const {
    return dateTime ? 0 : biasMinutes();
}

} // namespace reluva::x86
