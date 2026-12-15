// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/fs.h"
#include "common/md5.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <vector>

namespace reluva::fs {

std::string toLower(std::string_view s) {
    std::string out(s);
    for (char &c : out) // ASCII, as tolower in the C locale
        if (c >= 'A' && c <= 'Z')
            c = char(c + ('a' - 'A'));
    return out;
}

std::string normalizeDosPath(std::string_view path) {
    std::string out;
    out.reserve(path.size());
    for (size_t i = 0; i < path.size(); i++) {
        char c = path[i];
        // ISO 9660 version suffixes ("DEEP.EXE;1"), shown by some CD mounts.
        if (c == ';' && i + 1 < path.size() && path.find_first_not_of("0123456789", i + 1) == std::string_view::npos)
            break;
        if (c == '\\')
            c = '/';
        if (c == '/' && (out.empty() || out.back() == '/'))
            continue;
        out += char(std::toupper(static_cast<unsigned char>(c)));
    }
    if (!out.empty() && out.back() == '/')
        out.pop_back();
    return out;
}

bool windowsNameLess(std::string_view a, std::string_view b) {
    auto upper = [](char c) {
        return c >= 'a' && c <= 'z' ? static_cast<unsigned char>(c - 'a' + 'A') : static_cast<unsigned char>(c);
    };
    const size_t n = std::min(a.size(), b.size());
    for (size_t i = 0; i < n; ++i)
        if (upper(a[i]) != upper(b[i]))
            return upper(a[i]) < upper(b[i]);
    if (a.size() != b.size())
        return a.size() < b.size();
    return a < b;
}

std::string_view withoutIsoVersion(std::string_view name) {
    const size_t semi = name.rfind(';');
    if (semi == std::string_view::npos || semi + 1 == name.size() ||
        name.find_first_not_of("0123456789", semi + 1) != std::string_view::npos)
        return name;
    return name.substr(0, semi);
}

static std::optional<stdfs::path> findEntry(const stdfs::path &dir, const std::string &lowerName) {
    std::error_code ec;
    std::optional<stdfs::path> versioned; // "name;1", from a CD, if there's no plain "name"
    for (stdfs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = toLower(it->path().filename().string());
        if (name == lowerName)
            return it->path();
        if (!versioned && withoutIsoVersion(name) == lowerName)
            versioned = it->path();
    }
    return versioned;
}

static std::optional<stdfs::path> findPath(const stdfs::path &dir, std::string_view relative) {
    stdfs::path current = dir;
    size_t start = 0;
    while (start <= relative.size()) {
        size_t slash = relative.find('/', start);
        if (slash == std::string_view::npos)
            slash = relative.size();
        std::string_view part = relative.substr(start, slash - start);
        if (!part.empty()) {
            auto found = findEntry(current, toLower(part));
            if (!found)
                return std::nullopt;
            current = *found;
        }
        start = slash + 1;
    }
    return current;
}

std::optional<stdfs::path> findFile(const stdfs::path &dir, std::string_view relative) {
    auto found = findPath(dir, relative);
    std::error_code ec;
    if (!found || !stdfs::is_regular_file(*found, ec))
        return std::nullopt;
    return found;
}

std::optional<stdfs::path> findDirectory(const stdfs::path &dir, std::string_view relative) {
    auto found = findPath(dir, relative);
    std::error_code ec;
    if (!found || !stdfs::is_directory(*found, ec))
        return std::nullopt;
    return found;
}

std::vector<std::string> listFiles(const stdfs::path &dir) {
    std::vector<std::string> out;
    std::error_code ec;
    for (auto it = stdfs::recursive_directory_iterator(dir, ec); !ec && it != stdfs::recursive_directory_iterator();
         it.increment(ec)) {
        if (it->is_regular_file(ec))
            out.push_back(stdfs::relative(it->path(), dir, ec).generic_string());
    }
    std::sort(out.begin(), out.end(), [](const std::string &a, const std::string &b) { return windowsNameLess(a, b); });
    return out;
}

std::optional<std::string> md5File(const stdfs::path &file, uint64_t maxBytes) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return std::nullopt;

    Md5 md5;
    std::vector<char> buf(64 * 1024);
    uint64_t remaining = maxBytes ? maxBytes : UINT64_MAX;
    while (remaining > 0 && in) {
        auto want = static_cast<std::streamsize>(std::min<uint64_t>(buf.size(), remaining));
        in.read(buf.data(), want);
        std::streamsize got = in.gcount();
        if (got <= 0)
            break;
        md5.update(buf.data(), static_cast<size_t>(got));
        remaining -= static_cast<uint64_t>(got);
    }
    if (in.bad())
        return std::nullopt;
    return md5.hexDigest();
}

} // namespace reluva::fs
