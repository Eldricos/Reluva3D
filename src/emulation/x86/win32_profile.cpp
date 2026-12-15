// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// KERNEL32's INI files ("private profiles"), as Microsoft documents
// GetPrivateProfileStringA, GetPrivateProfileIntA and
// WritePrivateProfileStringA: found through Win32Process::mapPath, a name
// without a folder in the Windows folder; sections and keys matched
// ignoring case. A write keeps the file's other lines as they were.

#include "emulation/x86/win32.h"

#include "common/fs.h"
#include "common/stream.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

namespace reluva::x86 {

namespace {

namespace stdfs = std::filesystem;

std::string trimmed(const std::string &text) {
    const size_t first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos)
        return {};
    return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

// The file's lines, without their line ends; none if it isn't there.
std::vector<std::string> readLines(const std::optional<stdfs::path> &path) {
    std::vector<std::string> lines;
    std::vector<uint8_t> bytes;
    if (!path || !readFile(*path, bytes))
        return lines;
    std::string line;
    for (const uint8_t b : bytes) {
        if (b == '\n') {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            lines.push_back(line);
            line.clear();
        } else {
            line += char(b);
        }
    }
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

// "[name]" as name; none for another line.
std::optional<std::string> sectionName(const std::string &line) {
    const std::string t = trimmed(line);
    if (t.size() < 2 || t.front() != '[')
        return std::nullopt;
    const size_t close = t.find(']');
    if (close == std::string::npos)
        return std::nullopt;
    return trimmed(t.substr(1, close - 1));
}

// "key=value" split; none for a comment or a line without '='.
std::optional<std::pair<std::string, std::string>> keyValue(const std::string &line) {
    const std::string t = trimmed(line);
    if (t.empty() || t[0] == ';' || t[0] == '[')
        return std::nullopt;
    const size_t equals = t.find('=');
    if (equals == std::string::npos)
        return std::nullopt;
    return std::make_pair(trimmed(t.substr(0, equals)), trimmed(t.substr(equals + 1)));
}

bool same(const std::string &a, const std::string &b) {
    return fs::toLower(a) == fs::toLower(b);
}

// What GetPrivateProfileString copies: the names, each NUL-ended, then a
// second NUL; cut to fit, still ending in two NULs. Returns the count
// copied, the last NUL left out, as Windows does (size - 2 when cut).
uint32_t writeList(Cpu &c, uint32_t out, uint32_t size, const std::vector<std::string> &names) {
    if (!out || size < 2 || !c.valid(out, size))
        return 0;
    uint32_t at = 0;
    for (const std::string &name : names) {
        if (at + name.size() + 1 > size - 1) {
            const uint32_t room = size - 2 - at;
            for (uint32_t i = 0; i < room; ++i)
                c.write8(out + at + i, uint8_t(name[i]));
            c.write8(out + size - 2, 0);
            c.write8(out + size - 1, 0);
            return size - 2;
        }
        for (const char ch : name)
            c.write8(out + at++, uint8_t(ch));
        c.write8(out + at++, 0);
    }
    c.write8(out + at, 0);
    return at;
}

} // namespace

void Win32Process::addProfileStandIns() {
    const char *k = "KERNEL32.dll";
    // A name without a folder is the Windows folder's.
    const auto profilePath = [this](Cpu &c, uint32_t name) {
        const std::string file = name ? c.string(name) : std::string("win.ini");
        if (file.find('\\') == std::string::npos && file.find('/') == std::string::npos &&
            file.find(':') == std::string::npos)
            return "C:\\WINDOWS\\" + file;
        return fullPath(file);
    };
    const auto lookUp = [this](const std::string &path, const std::optional<std::string> &section,
                               const std::optional<std::string> &key) {
        std::vector<std::string> found;
        const auto lines = readLines(mapPath ? mapPath(path, false) : std::nullopt);
        bool inSection = false;
        for (const std::string &line : lines) {
            if (const auto name = sectionName(line)) {
                inSection = section && same(*name, *section);
                if (!section)
                    found.push_back(*name);
                continue;
            }
            if (!inSection)
                continue;
            if (const auto pair = keyValue(line)) {
                if (!key)
                    found.push_back(pair->first);
                else if (same(pair->first, *key))
                    return std::vector<std::string>{pair->second};
            }
        }
        return key ? std::vector<std::string>{} : found;
    };

    // GetPrivateProfileStringA(section, key, default, out, size, file): a
    // null section lists the sections, a null key the section's keys.
    stdcall(k, "GetPrivateProfileStringA", 6, [profilePath, lookUp](Cpu &c) {
        const std::string path = profilePath(c, c.arg(5));
        const uint32_t out = c.arg(3);
        const uint32_t size = c.arg(4);
        const std::optional<std::string> section =
            c.arg(0) ? std::optional<std::string>(c.string(c.arg(0))) : std::nullopt;
        const std::optional<std::string> key = c.arg(1) ? std::optional<std::string>(c.string(c.arg(1))) : std::nullopt;
        if (!section || !key)
            return writeList(c, out, size, lookUp(path, section, key));
        const auto found = lookUp(path, section, key);
        // The default loses its trailing spaces, as Windows has it.
        std::string value = found.empty() ? (c.arg(2) ? c.string(c.arg(2)) : std::string()) : found[0];
        if (found.empty())
            value.erase(value.find_last_not_of(' ') + 1);
        if (!out || !size || !c.valid(out, size))
            return 0u;
        const uint32_t copied = std::min<uint32_t>(uint32_t(value.size()), size - 1);
        c.writeString(out, value.substr(0, copied), size);
        return copied;
    });
    // GetPrivateProfileIntA(section, key, default, file): the value's
    // leading digits, as a number.
    stdcall(k, "GetPrivateProfileIntA", 4, [profilePath, lookUp](Cpu &c) {
        if (!c.arg(0) || !c.arg(1))
            return c.arg(2);
        const auto found = lookUp(profilePath(c, c.arg(3)), c.string(c.arg(0)), c.string(c.arg(1)));
        if (found.empty())
            return c.arg(2);
        return uint32_t(std::strtol(found[0].c_str(), nullptr, 10));
    });
    // WritePrivateProfileStringA(section, key, value, file): a null key
    // deletes the section, a null value the key.
    stdcall(k, "WritePrivateProfileStringA", 4, [this, profilePath](Cpu &c) {
        if (!c.arg(0) || !mapPath)
            return 0u;
        const std::string path = profilePath(c, c.arg(3));
        const auto destination = mapPath(path, true);
        if (!destination)
            return 0u;
        auto lines = readLines(mapPath(path, false));
        const std::string section = c.string(c.arg(0));
        const std::optional<std::string> key = c.arg(1) ? std::optional<std::string>(c.string(c.arg(1))) : std::nullopt;
        const std::optional<std::string> value =
            c.arg(2) ? std::optional<std::string>(c.string(c.arg(2))) : std::nullopt;
        // Where the section starts and ends.
        size_t begin = lines.size();
        for (size_t i = 0; i < lines.size(); ++i)
            if (const auto name = sectionName(lines[i]); name && same(*name, section)) {
                begin = i;
                break;
            }
        size_t end = begin;
        if (begin < lines.size())
            for (end = begin + 1; end < lines.size() && !sectionName(lines[end]); ++end) {}
        if (!key) {
            if (begin < lines.size())
                lines.erase(lines.begin() + std::ptrdiff_t(begin), lines.begin() + std::ptrdiff_t(end));
        } else {
            if (begin == lines.size()) {
                if (!value)
                    return 1u;
                lines.push_back("[" + section + "]");
                begin = lines.size() - 1;
                end = lines.size();
            }
            size_t at = end;
            for (size_t i = begin + 1; i < end; ++i)
                if (const auto pair = keyValue(lines[i]); pair && same(pair->first, *key)) {
                    at = i;
                    break;
                }
            if (!value) {
                if (at < end)
                    lines.erase(lines.begin() + std::ptrdiff_t(at));
            } else if (at < end) {
                lines[at] = *key + "=" + *value;
            } else {
                // After the section's last key, before blank lines that end it.
                size_t last = end;
                while (last > begin + 1 && trimmed(lines[last - 1]).empty())
                    --last;
                lines.insert(lines.begin() + std::ptrdiff_t(last), *key + "=" + *value);
            }
        }
        std::error_code error;
        stdfs::create_directories(destination->parent_path(), error);
        std::ofstream file(*destination, std::ios::binary | std::ios::trunc);
        for (const std::string &line : lines)
            file << line << "\r\n";
        return file ? 1u : 0u;
    });
}

} // namespace reluva::x86
