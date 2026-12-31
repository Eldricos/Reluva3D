// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Files, as KERNEL's functions and DOS's interrupt 21h give them, and the
// settings in WIN.INI and in files of a program's own.

#include "emulation/x86/win16.h"

#include "common/text.h"
#include "emulation/x86/win16_types.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <system_error>
#include <utility>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace reluva::x86 {

namespace {

namespace stdfs = std::filesystem;

// DOS's errors, given here as negative results.
enum DosError : int {
    kFileNotFound = 2,
    kPathNotFound = 3,
    kTooManyFiles = 4,
    kAccessDenied = 5,
    kBadHandle = 6,
    kNoMoreFiles = 18,
};
enum Access : int { kRead = 0, kWrite = 1, kReadWrite = 2 };

constexpr int kFirstHandle = 5; // those before are the standard ones
constexpr int kEndHandle = 255;
constexpr uint16_t kReadOnly = 1;
constexpr uint16_t kFolder = 0x10;
constexpr uint16_t kArchive = 0x20;
constexpr uint16_t kFailed = 0xffff; // what KERNEL's functions give
constexpr const char *kWindowsFolder = "C:\\WINDOWS\\";
constexpr const char *kProfile = "C:\\WINDOWS\\WIN.INI";

uint32_t orFailed(int64_t result) {
    return result < 0 ? 0xffffffffu : uint32_t(result);
}

std::string hexByte(uint8_t v) {
    return text::format("%02x", v);
}

// The section a line starts, or nothing.
std::optional<std::string> sectionOf(const std::string &line) {
    const std::string s = text::trim(line);
    if (s.size() < 2 || s.front() != '[' || s.find(']') == std::string::npos)
        return std::nullopt;
    return s.substr(1, s.find(']') - 1);
}

// The key a line sets, or nothing.
std::optional<std::string> keyOf(const std::string &line) {
    const size_t equals = line.find('=');
    if (equals == std::string::npos || text::trim(line).starts_with(';'))
        return std::nullopt;
    return text::trim(line.substr(0, equals));
}

bool isKey(const std::string &line, std::string_view key) {
    const auto name = keyOf(line);
    return name && text::equalsIgnoreCase(*name, key);
}

// A settings file named without a folder is in Windows' own.
std::string profilePath(const std::string &name) {
    return name.find_first_of("\\/:") == std::string::npos ? kWindowsFolder + name : name;
}

// As DOS keeps it, in UTC: the date high, and the time in steps of 2 seconds.
uint32_t dosTime(stdfs::file_time_type t) {
    using namespace std::chrono;
    const auto since = duration_cast<system_clock::duration>(t - stdfs::file_time_type::clock::now());
    const auto at = floor<seconds>(system_clock::now() + since);
    const auto day = floor<days>(at);
    const year_month_day date(day);
    const hh_mm_ss time(at - day);
    constexpr int kFirstYear = 1980;
    const int year = std::clamp(int(date.year()) - kFirstYear, 0, 127);
    return uint32_t(year) << 25 | unsigned(date.month()) << 21 | unsigned(date.day()) << 16 |
           uint32_t(time.hours().count()) << 11 | uint32_t(time.minutes().count()) << 5 |
           uint32_t(time.seconds().count() / 2);
}

uint32_t numberOf(const std::string &value, uint16_t otherwise) {
    return value.empty() ? uint32_t(otherwise) : uint32_t(uint16_t(std::strtol(value.c_str(), nullptr, 10)));
}

} // namespace

std::string Win16Process::fullPath(std::string_view path) const {
    std::string s = text::toUpper(path);
    std::ranges::replace(s, '/', '\\');
    std::string drive = _folder.substr(0, 2);
    if (s.size() >= 2 && s[1] == ':') {
        drive = s.substr(0, 2);
        s.erase(0, 2);
    }
    if (s.empty() || s[0] != '\\') // another drive's current folder is its top one
        s = (_folder.starts_with(drive) ? _folder.substr(2) : "\\") + s;
    std::vector<std::string> parts;
    for (const std::string &part : text::split(s, '\\')) {
        if (part == "..") {
            if (!parts.empty())
                parts.pop_back();
        } else if (!part.empty() && part != ".") {
            parts.push_back(part);
        }
    }
    std::string whole = drive;
    for (const std::string &part : parts)
        whole += "\\" + part;
    return parts.empty() ? whole + "\\" : whole;
}

std::optional<stdfs::path> Win16Process::hostPath(std::string_view path, bool forWriting) const {
    return mapPath ? mapPath(fullPath(path), forWriting) : std::nullopt;
}

std::vector<Win16Process::Listed> Win16Process::list(const std::string &path) const {
    const std::string whole = fullPath(path);
    const size_t slash = whole.rfind('\\');
    const std::string folder = whole.substr(0, std::max<size_t>(slash, 3));
    const std::string pattern = whole.substr(slash + 1);
    std::error_code ec;
    std::vector<stdfs::path> places;
    if (listedFolders)
        places = listedFolders(folder);
    else if (const auto place = hostPath(folder, false))
        places = {*place};
    std::map<std::string, Listed> found; // of the same name, the last's
    const auto matches = [&pattern](const std::string &name) {
        // To DOS, a name with no dot has an empty extension.
        const auto dotted = [](const std::string &s) { return s.find('.') == std::string::npos ? s + '.' : s; };
        return text::matchGlob(dotted(name), dotted(pattern));
    };
    // The folders the program's own is in are there, wherever that is here.
    const std::string inside = folder.ends_with('\\') ? folder : folder + '\\';
    if (_path.starts_with(inside) && _path.find('\\', inside.size()) != std::string::npos) {
        const std::string name = _path.substr(inside.size(), _path.find('\\', inside.size()) - inside.size());
        if (matches(name))
            found[name] = {name, true};
    }
    // Windows' folder may be kept in one of these.
    const auto windows = hostPath(kWindowsFolder, false);
    for (const stdfs::path &place : places)
        for (const auto &entry : stdfs::directory_iterator(place, ec)) {
            constexpr size_t kLongestName = 8;
            constexpr size_t kLongestExtension = 3;
            const std::string name = text::toUpper(entry.path().filename().string());
            const size_t dot = name.find('.');
            const bool dosName = !name.empty() && dot && std::min(dot, name.size()) <= kLongestName &&
                                 (dot == std::string::npos || (name.size() - dot - 1 <= kLongestExtension &&
                                                               name.find('.', dot + 1) == std::string::npos));
            if (!dosName || !matches(name) || entry.path() == windows)
                continue;
            const bool isFolder = entry.is_directory(ec);
            const auto size = isFolder ? 0 : entry.file_size(ec);
            found[name] = {name, isFolder, ec ? 0 : uint32_t(size), dosTime(entry.last_write_time(ec))};
        }
    std::vector<Listed> all;
    for (auto &[name, listed] : found)
        all.push_back(std::move(listed));
    return all;
}

int Win16Process::openFile(const std::string &path, int access, bool create) {
    const std::optional<stdfs::path> host = hostPath(path, create || access != kRead);
    std::error_code ec;
    if (!host)
        return -(create ? kAccessDenied : kFileNotFound);
    if (!create && !stdfs::is_regular_file(*host, ec))
        return -kFileNotFound;
    int handle = kFirstHandle;
    while (_files.contains(handle))
        ++handle;
    if (handle >= kEndHandle)
        return -kTooManyFiles;
    OpenFile f;
    f.access = create ? kReadWrite : access;
    f.file.reset(std::fopen(host->string().c_str(), create ? "w+b" : access == kRead ? "rb" : "r+b"));
    if (!f.file)
        return -(create ? kPathNotFound : kAccessDenied);
    _files[handle] = std::move(f);
    return handle;
}

int Win16Process::closeFile(int handle) {
    return _files.erase(handle) ? 0 : -kBadHandle;
}

int32_t Win16Process::readFile(int handle, FarPointer to, uint16_t size) {
    const auto it = _files.find(handle);
    if (it == _files.end())
        return -kBadHandle;
    if (!size)
        return 0;
    uint8_t *at = _cpu.at(to, size);
    if (!at || it->second.access == kWrite)
        return -kAccessDenied;
    std::fseek(it->second.file.get(), 0, SEEK_CUR); // between writing and reading
    return int32_t(std::fread(at, 1, size, it->second.file.get()));
}

int32_t Win16Process::writeFile(int handle, FarPointer from, uint16_t size) {
    const auto it = _files.find(handle);
    if (it == _files.end())
        return -kBadHandle;
    if (it->second.access == kRead)
        return -kAccessDenied;
    std::FILE *file = it->second.file.get();
    std::fseek(file, 0, SEEK_CUR);
    if (!size) { // DOS cuts or lengthens the file to here
        std::fflush(file);
        const long end = std::ftell(file);
#ifdef _WIN32
        return end < 0 || _chsize(_fileno(file), end) ? -kAccessDenied : 0;
#else
        return end < 0 || ftruncate(fileno(file), end) ? -kAccessDenied : 0;
#endif
    }
    const uint8_t *at = _cpu.at(from, size);
    if (!at)
        return -kAccessDenied;
    const size_t written = std::fwrite(at, 1, size, file);
    // As DOS does: for other handles to the file, and in case it's never closed.
    return std::fflush(file) ? -kAccessDenied : int32_t(written);
}

int64_t Win16Process::seekFile(int handle, int32_t offset, int from) {
    const auto it = _files.find(handle);
    if (it == _files.end())
        return -kBadHandle;
    const int whence = from == 0 ? SEEK_SET : from == 1 ? SEEK_CUR : SEEK_END;
    if (std::fseek(it->second.file.get(), offset, whence))
        return -kAccessDenied;
    return std::ftell(it->second.file.get());
}

void Win16Process::provideFiles() {
    provide("KERNEL", 81, "_lclose", {2},
            [this](const Arguments &a) { return orFailed(closeFile(a.word(0))) & kFailed; });
    provide("KERNEL", 82, "_lread", {2, 4, 2},
            [this](const Arguments &a) { return orFailed(readFile(a.word(0), a.dword(1), a.word(2))) & kFailed; });
    provide("KERNEL", 83, "_lcreat", {4, 2},
            [this](const Arguments &a) { return orFailed(openFile(a.string(0), kReadWrite, true)) & kFailed; });
    provide("KERNEL", 84, "_llseek", {2, 4, 2},
            [this](const Arguments &a) { return orFailed(seekFile(a.word(0), int32_t(a.dword(1)), a.word(2))); });
    provide("KERNEL", 85, "_lopen", {4, 2}, [this](const Arguments &a) {
        return orFailed(openFile(a.string(0), a.word(1) & 3, false)) & kFailed; // the rest is for sharing
    });
    provide("KERNEL", 86, "_lwrite", {2, 4, 2},
            [this](const Arguments &a) { return orFailed(writeFile(a.word(0), a.dword(1), a.word(2))) & kFailed; });
    _loader.addFunction("KERNEL", 102, "DOS3Call", [this](Cpu16 &) {
        dos(0x21);
        return uint16_t(0);
    });
}

// DOS. The registers are the program's, and so are the results: the same by
// interrupt as by KERNEL's function for programs that would rather call it.

bool Win16Process::dos(uint8_t number) {
    constexpr uint8_t kDos = 0x21;
    constexpr uint8_t kMultiplex = 0x2f; // for programs that may be resident: none answers
    if (number == kMultiplex)
        return true;
    if (number != kDos)
        return false;
    const auto function = uint8_t(_cpu.get16(Cpu16::AX) >> 8);
    if (!dosFunction(function))
        _cpu.abort("DOS function " + hexByte(function) + "h isn't supported");
    return true;
}

void Win16Process::dosResult(uint32_t result, int error) {
    _cpu.set16(Cpu16::AX, uint16_t(error ? uint32_t(error) : result));
    _cpu.flags = error ? _cpu.flags | Cpu16::CF : _cpu.flags & ~uint32_t(Cpu16::CF);
}

bool Win16Process::setFolder(std::string_view path) {
    const std::string folder = fullPath(path);
    const auto host = hostPath(folder, false);
    std::error_code ec;
    if (folder.size() != 3 && !(host && stdfs::is_directory(*host, ec)))
        return false;
    if (folder.front() == _folder.front())
        _folder = folder.ends_with('\\') ? folder : folder + "\\";
    return true;
}

// Files that match, and folders too if they're asked for.
void Win16Process::findFirst(const std::string &path, uint16_t attributes) {
    Search search;
    for (Listed &listed : list(path))
        if (!listed.isFolder || attributes & kFolder)
            search.found.push_back(std::move(listed));
    if (search.found.empty()) {
        dosResult(0, kNoMoreFiles);
        return;
    }
    const uint32_t number = _searchCount++;
    _searches[number % _searches.size()] = std::move(search);
    _cpu.write32(_found, number);
    findNext();
}

// The search's number is in the part of the block that's DOS's own; after it
// the file's attributes, time, date, size and name.
void Win16Process::findNext() {
    constexpr uint32_t kSize = 43;
    const uint32_t number = _cpu.at(_found, kSize) ? _cpu.read32(_found) : _searchCount;
    const bool known = number < _searchCount && _searchCount - number <= _searches.size();
    Search *search = known ? &_searches[number % _searches.size()] : nullptr;
    if (!search || search->next >= search->found.size()) {
        dosResult(0, kNoMoreFiles);
        return;
    }
    const Listed &listed = search->found[search->next++];
    _cpu.write8(_found + 21, uint8_t(listed.isFolder ? kFolder : kArchive));
    _cpu.write32(_found + 22, listed.written);
    _cpu.write32(_found + 26, listed.size);
    copyString(_cpu, _found + 30, 13, listed.name);
    dosResult(0, 0);
}

bool Win16Process::dosFunction(uint8_t function) {
    const uint16_t ax = _cpu.get16(Cpu16::AX);
    const uint16_t bx = _cpu.get16(Cpu16::BX);
    const uint16_t cx = _cpu.get16(Cpu16::CX);
    const uint16_t dx = _cpu.get16(Cpu16::DX);
    const FarPointer dsDx = farPointer(_cpu.segment(Cpu16::DS), dx);
    const auto give = [this](int64_t result) { dosResult(uint32_t(result), result < 0 ? int(-result) : 0); };
    const auto setAl = [this](uint8_t v) { _cpu.set16(Cpu16::AX, uint16_t((_cpu.get16(Cpu16::AX) & 0xff00) | v)); };
    std::error_code ec;
    switch (function) {
    case 0x0e: { // set the current drive, and get how many there are
        const auto drive = char('A' + (dx & 0xff));
        if (_folder[0] != drive)
            _folder = std::string(1, drive) + ":\\";
        setAl(26);
        return true;
    }
    case 0x19: // get the current drive
        setAl(uint8_t(_folder[0] - 'A'));
        return true;
    case 0x1a: // set and get where what's found goes
        _found = dsDx;
        return true;
    case 0x2f:
        _cpu.set16(Cpu16::BX, uint16_t(_found));
        _cpu.setSegment(Cpu16::ES, uint16_t(_found >> 16));
        return true;
    case 0x4e:
        findFirst(_cpu.string(dsDx), cx);
        return true;
    case 0x4f:
        findNext();
        return true;
    case 0x25: // set and get an interrupt's vector, which nothing calls
        _vectors[ax & 0xff] = dsDx;
        return true;
    case 0x35:
        _cpu.set16(Cpu16::BX, uint16_t(_vectors[ax & 0xff]));
        _cpu.setSegment(Cpu16::ES, uint16_t(_vectors[ax & 0xff] >> 16));
        return true;
    case 0x30: // version 5.0
        _cpu.set16(Cpu16::AX, 5);
        _cpu.set16(Cpu16::BX, 0);
        _cpu.set16(Cpu16::CX, 0);
        return true;
    case 0x36: // a drive's free space: 512 MB of 1 GB, in clusters of 32 sectors
        _cpu.set16(Cpu16::AX, 32);
        _cpu.set16(Cpu16::BX, 0x8000);
        _cpu.set16(Cpu16::CX, 512);
        _cpu.set16(Cpu16::DX, 0xffff);
        return true;
    case 0x3c:
        give(openFile(_cpu.string(dsDx), kReadWrite, true));
        return true;
    case 0x3d:
        give(openFile(_cpu.string(dsDx), ax & 3, false));
        return true;
    case 0x3e:
        give(closeFile(bx));
        return true;
    case 0x3f:
        give(readFile(bx, dsDx, cx));
        return true;
    case 0x40:
        give(writeFile(bx, dsDx, cx));
        return true;
    case 0x41: {
        const auto host = hostPath(_cpu.string(dsDx), true);
        give(host && stdfs::remove(*host, ec) ? 0 : -kFileNotFound);
        return true;
    }
    case 0x42: {
        const int64_t at = seekFile(bx, int32_t(uint32_t(cx) << 16 | dx), ax & 0xff);
        give(at);
        if (at >= 0)
            _cpu.set16(Cpu16::DX, uint16_t(at >> 16));
        return true;
    }
    case 0x43: { // attributes: they can be read, and setting them does nothing
        const std::string path = fullPath(_cpu.string(dsDx));
        if (isGivenLibrary(path)) {
            _cpu.set16(Cpu16::CX, kArchive);
            give(0);
            return true;
        }
        const auto host = hostPath(path, false);
        if (!host || !stdfs::exists(*host, ec)) {
            give(-kFileNotFound);
            return true;
        }
        if (!(ax & 0xff)) {
            const bool writable =
                (stdfs::status(*host, ec).permissions() & stdfs::perms::owner_write) != stdfs::perms::none;
            _cpu.set16(Cpu16::CX, writable ? kArchive : uint16_t(kArchive | kReadOnly));
        }
        give(0);
        return true;
    }
    case 0x44: { // what a handle is: a file on this drive, or for the standard ones a device
        if (ax & 0xff)
            return false;
        const bool file = _files.contains(bx);
        give(file || bx < kFirstHandle ? 0 : -kBadHandle);
        _cpu.set16(Cpu16::DX, file ? uint16_t(_folder[0] - 'A') : uint16_t(0x80));
        return true;
    }
    case 0x3b: { // set the current folder
        give(setFolder(_cpu.string(dsDx)) ? 0 : -kPathNotFound);
        return true;
    }
    case 0x47: { // get it, without its drive and first backslash
        const auto drive = char('A' + (dx & 0xff) - 1);
        std::string folder;
        if ((!(dx & 0xff) || drive == _folder[0]) && _folder.size() > 3)
            folder = _folder.substr(3, _folder.size() - 4);
        const FarPointer to = farPointer(_cpu.segment(Cpu16::DS), _cpu.get16(Cpu16::SI));
        uint8_t *at = _cpu.at(to, uint32_t(folder.size() + 1));
        if (at) {
            std::ranges::copy(folder, at);
            at[folder.size()] = 0;
        }
        give(at ? 0 : -kAccessDenied);
        return true;
    }
    case 0x4c:
        _exitCode = uint8_t(ax);
        _cpu.abort("the program ended");
        return true;
    case 0x56: {
        const auto from = hostPath(_cpu.string(dsDx), true);
        const auto to = hostPath(_cpu.string(farPointer(_cpu.segment(Cpu16::ES), _cpu.get16(Cpu16::DI))), true);
        if (!from || !to || !stdfs::exists(*from, ec) || stdfs::exists(*to, ec)) {
            give(!from || !stdfs::exists(*from, ec) ? -kFileNotFound : -kAccessDenied);
            return true;
        }
        stdfs::rename(*from, *to, ec);
        give(ec ? -kAccessDenied : 0);
        return true;
    }
    default:
        return false;
    }
}

// Settings files.

std::vector<std::string> Win16Process::readProfile(const std::string &file) const {
    std::vector<std::string> lines;
    const auto host = hostPath(file, false);
    if (!host)
        return lines;
    std::ifstream in(*host, std::ios::binary);
    for (std::string line; std::getline(in, line);) {
        if (line.ends_with('\r'))
            line.pop_back();
        lines.push_back(line);
    }
    return lines;
}

std::string Win16Process::profileString(std::string_view section, std::string_view key) const {
    return profileString(kProfile, section, key);
}

std::string Win16Process::profileString(const std::string &file, std::string_view section, std::string_view key) const {
    bool inside = false;
    for (const std::string &line : readProfile(file)) {
        if (const auto name = sectionOf(line))
            inside = text::equalsIgnoreCase(*name, section);
        else if (inside && isKey(line, key))
            return text::trim(line.substr(line.find('=') + 1));
    }
    return "";
}

// GetPrivateProfileString: a value without the quotes around it, or with no
// key named the section's keys, each with a NUL and another after the last.
uint32_t Win16Process::profileText(const std::string &file, const Arguments &a) {
    std::string out;
    if (a.dword(1)) {
        out = profileString(file, a.string(0), a.string(1));
        if (out.empty())
            out = a.string(2);
        else if (out.size() >= 2 && out.front() == out.back() && (out.front() == '"' || out.front() == '\''))
            out = out.substr(1, out.size() - 2);
    } else {
        bool inside = false;
        for (const std::string &line : readProfile(file)) {
            if (const auto name = sectionOf(line))
                inside = text::equalsIgnoreCase(*name, a.string(0));
            else if (const auto key = keyOf(line); inside && key)
                out += *key + '\0';
        }
    }
    const size_t ends = a.dword(1) ? 1 : 2;
    const uint16_t room = a.word(4);
    uint8_t *to = _cpu.at(a.dword(3), room);
    if (!to || room < ends)
        return 0;
    const size_t length = std::min<size_t>(out.size(), room - ends);
    std::copy_n(out.begin(), length, to);
    std::fill_n(to + length, ends, uint8_t(0));
    return uint32_t(length);
}

// With no key it's the whole section that goes, and with no value the key.
bool Win16Process::writeProfile(const std::string &file, const std::string &section, const std::string &key,
                                std::optional<std::string> value) {
    std::vector<std::string> lines = readProfile(file);
    const auto host = hostPath(file, true);
    if (!host)
        return false;
    const auto first = std::ranges::find_if(lines, [&](const std::string &line) {
        const auto name = sectionOf(line);
        return name && text::equalsIgnoreCase(*name, section);
    });
    if (first == lines.end()) {
        if (value) {
            lines.push_back("[" + section + "]");
            lines.push_back(key + "=" + *value);
        }
    } else {
        const auto end = std::find_if(first + 1, lines.end(), [](const std::string &l) { return bool(sectionOf(l)); });
        const auto old = std::find_if(first + 1, end, [&](const std::string &line) { return isKey(line, key); });
        if (key.empty())
            lines.erase(first, end);
        else if (old != end && value)
            *old = key + "=" + *value;
        else if (old != end)
            lines.erase(old);
        else if (value)
            lines.insert(first + 1, key + "=" + *value);
    }
    std::ofstream out(*host, std::ios::binary | std::ios::trunc);
    for (const std::string &line : lines)
        out << line << "\r\n";
    return bool(out);
}

void Win16Process::provideProfiles() {
    // The arguments are WIN.INI's functions', and then the file.
    const auto write = [this](const std::string &file, const Arguments &a) {
        std::optional<std::string> value;
        if (a.dword(1) && a.dword(2))
            value = a.string(2);
        return a.dword(0) && writeProfile(file, a.string(0), a.string(1), value) ? 1u : 0u;
    };
    provide("KERNEL", 57, "GetProfileInt", {4, 4, 2},
            [this](const Arguments &a) { return numberOf(profileString(a.string(0), a.string(1)), a.word(2)); });
    provide("KERNEL", 59, "WriteProfileString", {4, 4, 4}, [write](const Arguments &a) { return write(kProfile, a); });
    provide("KERNEL", 127, "GetPrivateProfileInt", {4, 4, 2, 4}, [this](const Arguments &a) {
        return numberOf(profileString(profilePath(a.string(3)), a.string(0), a.string(1)), a.word(2));
    });
    provide("KERNEL", 128, "GetPrivateProfileString", {4, 4, 4, 4, 2, 4},
            [this](const Arguments &a) { return profileText(profilePath(a.string(5)), a); });
    provide("KERNEL", 129, "WritePrivateProfileString", {4, 4, 4, 4},
            [write](const Arguments &a) { return write(profilePath(a.string(3)), a); });
}

} // namespace reluva::x86
