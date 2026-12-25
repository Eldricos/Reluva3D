// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/fs.h"
#include "common/md5.h"
#include "common/text.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <system_error>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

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

static std::optional<stdfs::path> findEntry(const stdfs::path &dir, std::string_view wanted) {
    const std::string lowerName = toLower(asUtf8(wanted));
    std::error_code ec;
    std::optional<stdfs::path> versioned; // "name;1", from a CD, if there's no plain "name"
    for (stdfs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = toLower(toUtf8(it->path().filename()));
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
        if (part == "." || part == "..")
            return std::nullopt;
        if (!part.empty()) {
#if !defined(_WIN32) && !defined(__APPLE__)
            std::error_code ec;
            // Most names are given as they are: no need to read the folder.
            // (Where the file system ignores case, that finds its spelling.)
            if (stdfs::exists(current / part, ec)) {
                current /= part;
                start = slash + 1;
                continue;
            }
#endif
            auto found = findEntry(current, part);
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

std::optional<stdfs::path> pathInside(const stdfs::path &dir, std::string_view relative) {
    stdfs::path out = dir;
    bool named = false;
    for (size_t start = 0; start <= relative.size();) {
        const size_t slash = std::min(relative.find('/', start), relative.size());
        const std::string_view part = relative.substr(start, slash - start);
        if (part == "." || part == ".." || part.find_first_of(":\\") != std::string_view::npos)
            return std::nullopt;
        if (!part.empty()) {
            out /= fromGame(part);
            named = true;
        }
        start = slash + 1;
    }
    return named ? std::optional(out) : std::nullopt;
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

stdfs::path fromUtf8(std::string_view utf8) {
    return stdfs::path(std::u8string(utf8.begin(), utf8.end()));
}

std::string toUtf8(const stdfs::path &path) {
#ifdef _WIN32
    // Not u8string, which throws at a name that isn't proper UTF-16: a disk may hold one.
    const std::wstring &name = path.native();
    return text::utf16leToUtf8(reinterpret_cast<const uint16_t *>(name.data()), name.size());
#else
    const std::u8string u = path.u8string();
    return std::string(u.begin(), u.end());
#endif
}

#ifdef _WIN32
namespace {

// The code page Windows has for programs that don't ask for UTF-8.
UINT systemCodePage() {
    DWORD page = 0;
    GetLocaleInfoEx(LOCALE_NAME_SYSTEM_DEFAULT, LOCALE_IDEFAULTANSICODEPAGE | LOCALE_RETURN_NUMBER,
                    reinterpret_cast<LPWSTR>(&page), sizeof page / sizeof(wchar_t));
    return page != 0 && page != CP_UTF8 ? page : 1252; // some languages have none
}

} // namespace

std::string asUtf8(std::string_view text) {
    const int size = int(text.size());
    if (size == 0 || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), size, nullptr, 0) > 0)
        return std::string(text);
    const UINT page = systemCodePage();
    std::wstring wide(size_t(MultiByteToWideChar(page, 0, text.data(), size, nullptr, 0)), L'\0');
    MultiByteToWideChar(page, 0, text.data(), size, wide.data(), int(wide.size()));
    return toUtf8(stdfs::path(wide));
}

stdfs::path fromGame(std::string_view name) {
    return fromUtf8(asUtf8(name));
}

std::string toGame(const stdfs::path &name) {
    const std::wstring &wide = name.native();
    const UINT page = systemCodePage();
    std::string text(size_t(WideCharToMultiByte(page, 0, wide.data(), int(wide.size()), nullptr, 0, nullptr, nullptr)),
                     '\0');
    WideCharToMultiByte(page, 0, wide.data(), int(wide.size()), text.data(), int(text.size()), nullptr, nullptr);
    return text;
}
#else
std::string asUtf8(std::string_view text) {
    return std::string(text);
}

stdfs::path fromGame(std::string_view name) {
    return stdfs::path(name);
}

std::string toGame(const stdfs::path &name) {
    return name.string();
}
#endif

std::string fileUrl(const stdfs::path &path) {
    const std::u8string utf8 = path.generic_u8string();
    std::string url = "file://";
    if (!utf8.empty() && utf8.front() != u8'/') // a Windows drive
        url += '/';
    constexpr std::string_view kPlain = "/:-_.~";
    constexpr char kHex[] = "0123456789ABCDEF";
    for (const char8_t byte : utf8) {
        const char c = char(byte);
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            kPlain.find(c) != std::string_view::npos) {
            url += c;
        } else {
            url += '%';
            url += kHex[uint8_t(byte) >> 4];
            url += kHex[uint8_t(byte) & 15];
        }
    }
    return url;
}

} // namespace reluva::fs
