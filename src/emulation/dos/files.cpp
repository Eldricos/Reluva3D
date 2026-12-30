// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/files.h"

#include "common/text.h"

#include <algorithm>
#include <chrono>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace reluva::dos {

namespace stdfs = std::filesystem;

namespace {

constexpr int kEndHandle = 255;

// A name the program can see: 8.3, not one of the host's hidden ones.
bool isDosName(const std::string &name) {
    const size_t dot = name.find('.');
    return !name.empty() && name[0] != '.' && std::min(dot, name.size()) <= 8 &&
           (dot == std::string::npos || (name.size() - dot <= 4 && name.find('.', dot + 1) == std::string::npos));
}

// A name or pattern as DOS's directory entries keep them: 8 and 3
// characters, blanks after; `*` fills the rest of its part with `?`.
std::string padded(std::string_view s) {
    const size_t dot = s.find('.');
    const std::string_view name = s.substr(0, dot);
    const std::string_view ext = dot == std::string_view::npos ? std::string_view() : s.substr(dot + 1);
    std::string out(11, ' ');
    const auto fill = [&out](std::string_view part, size_t at, size_t length) {
        for (size_t i = 0; i < length && i < part.size(); ++i) {
            if (part[i] == '*') {
                std::fill(out.begin() + long(at + i), out.begin() + long(at + length), '?');
                return;
            }
            out[at + i] = part[i];
        }
    };
    fill(name, 0, 8);
    fill(ext, 8, 3);
    return out;
}

// A host's time as DOS's time and date, in UTC; before 1980, 1 January 1980.
void dosTime(stdfs::file_time_type when, uint16_t &time, uint16_t &date) {
    using namespace std::chrono;
    // file_clock's epoch isn't system_clock's everywhere: by the two clocks'
    // now, which aren't read at the same instant, so to the nearest second
    // (truncated, macOS's took a time set a second early).
    const auto sys = round<seconds>(system_clock::now() + (when - stdfs::file_time_type::clock::now()));
    const auto days = floor<std::chrono::days>(sys);
    const year_month_day ymd(days);
    const hh_mm_ss<seconds> hms(sys - days);
    const int y = int(ymd.year());
    if (y < 1980) {
        time = 0;
        date = 1 << 5 | 1;
        return;
    }
    time = uint16_t(hms.hours().count() << 11 | hms.minutes().count() << 5 | hms.seconds().count() / 2);
    date = uint16_t(std::min(y - 1980, 127) << 9 | unsigned(ymd.month()) << 5 | unsigned(ymd.day()));
}

stdfs::file_time_type hostTime(uint16_t time, uint16_t date) {
    using namespace std::chrono;
    const year_month_day ymd(year(1980 + (date >> 9)), month(date >> 5 & 15), day(date & 31));
    const sys_seconds sys = sys_days(ymd) + hours(time >> 11) + minutes(time >> 5 & 63) + seconds((time & 31) * 2);
    return stdfs::file_time_type::clock::now() +
           duration_cast<stdfs::file_time_type::duration>(sys - system_clock::now());
}

} // namespace

void Files::setCurrent(std::string folder) {
    if (!folder.ends_with('\\'))
        folder += '\\';
    _folder = text::toUpper(folder);
}

void Files::setDrive(char drive) {
    if (_folder[0] != drive)
        _folder = std::string(1, drive) + ":\\";
}

std::string Files::fullPath(std::string_view path) const {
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

std::optional<stdfs::path> Files::hostPath(std::string_view path, bool forWriting) const {
    return mapPath ? mapPath(fullPath(path), forWriting) : std::nullopt;
}

bool Files::setFolder(std::string_view path) {
    const std::string folder = fullPath(path);
    const auto host = hostPath(folder, false);
    std::error_code ec;
    if (folder.size() != 3 && !(host && stdfs::is_directory(*host, ec)))
        return false;
    if (folder.front() == _folder.front())
        _folder = folder.ends_with('\\') ? folder : folder + "\\";
    return true;
}

bool Files::namesNul(std::string_view path) {
    const size_t slash = path.find_last_of("\\:");
    std::string_view name = slash == std::string_view::npos ? path : path.substr(slash + 1);
    name = name.substr(0, name.find('.'));
    return text::toUpper(std::string(name)) == "NUL";
}

bool Files::isNul(int handle) const {
    const OpenFile *f = find(handle);
    return f && f->nul;
}

std::optional<stdfs::path> Files::hostFor(const std::string &whole, bool forWriting) const {
    if (namesNul(whole))
#ifdef _WIN32
        return stdfs::path("NUL");
#else
        return stdfs::path("/dev/null");
#endif
    return mapPath ? mapPath(whole, forWriting) : std::nullopt;
}

int Files::freeHandle() const {
    int handle = kFirstHandle;
    while (_open.contains(handle))
        ++handle;
    return handle < kEndHandle ? handle : -kTooManyFiles;
}

Files::OpenFile *Files::find(int handle) {
    const auto it = _open.find(handle);
    return it == _open.end() ? nullptr : &it->second;
}

const Files::OpenFile *Files::find(int handle) const {
    const auto it = _open.find(handle);
    return it == _open.end() ? nullptr : &it->second;
}

int Files::open(const std::string &path, int access, bool create) {
    if (access < kRead || access > kReadWrite)
        return -kInvalidAccess;
    const std::string whole = fullPath(path);
    const bool nul = namesNul(whole);
    const std::optional<stdfs::path> host = hostFor(whole, create || access != kRead);
    std::error_code ec;
    if (!host) // a path the machine won't give the program
        return -(create ? kAccessDenied : kFileNotFound);
    if (!nul && !create && !stdfs::is_regular_file(*host, ec))
        return stdfs::is_directory(*host, ec) ? -kAccessDenied : -kFileNotFound;
    const int handle = freeHandle();
    if (handle < 0)
        return handle;
    OpenFile f;
    f.host = *host;
    f.path = whole;
    f.access = create ? kReadWrite : access;
    f.nul = nul;
    // NUL opened for reading and writing whatever's asked: nothing to make.
    std::FILE *file = std::fopen(host->string().c_str(), nul ? "r+b" : create ? "w+b" : access == kRead ? "rb" : "r+b");
    if (!file)
        return -(create ? kPathNotFound : kAccessDenied);
    f.file.reset(file, FileCloser{});
    _open[handle] = std::move(f);
    return handle;
}

int Files::createNew(const std::string &path) {
    if (namesNul(fullPath(path)))
        return open(path, kReadWrite, true);
    const auto host = hostPath(path, false);
    std::error_code ec;
    if (host && stdfs::exists(*host, ec))
        return -kFileExists;
    return open(path, kReadWrite, true);
}

int Files::close(int handle) {
    return _open.erase(handle) ? 0 : -kBadHandle;
}

int32_t Files::read(int handle, std::span<uint8_t> to) {
    OpenFile *f = find(handle);
    if (!f)
        return -kBadHandle;
    if (f->access == kWrite)
        return -kAccessDenied;
    if (to.empty())
        return 0;
    std::fseek(f->file.get(), 0, SEEK_CUR); // between writing and reading
    return int32_t(std::fread(to.data(), 1, to.size(), f->file.get()));
}

int32_t Files::write(int handle, std::span<const uint8_t> from) {
    OpenFile *f = find(handle);
    if (!f)
        return -kBadHandle;
    if (f->access == kRead)
        return -kAccessDenied;
    std::FILE *file = f->file.get();
    std::fseek(file, 0, SEEK_CUR);
    if (from.empty() && f->nul)
        return 0;
    if (from.empty()) { // DOS cuts or lengthens the file to here
        std::fflush(file);
        const long end = std::ftell(file);
#ifdef _WIN32
        return end < 0 || _chsize(_fileno(file), end) ? -kAccessDenied : 0;
#else
        return end < 0 || ftruncate(fileno(file), end) ? -kAccessDenied : 0;
#endif
    }
    const size_t written = std::fwrite(from.data(), 1, from.size(), file);
    // As DOS does: for other handles to the file, and in case it's never closed.
    return std::fflush(file) ? -kAccessDenied : int32_t(written);
}

int64_t Files::seek(int handle, int64_t offset, int from) {
    OpenFile *f = find(handle);
    if (!f)
        return -kBadHandle;
    if (from < 0 || from > 2)
        return -kInvalidFunction;
    const int whence = from == 0 ? SEEK_SET : from == 1 ? SEEK_CUR : SEEK_END;
    if (std::fseek(f->file.get(), long(offset), whence))
        return -kAccessDenied;
    return std::ftell(f->file.get());
}

std::optional<Files::Status> Files::status(int handle) const {
    const OpenFile *f = find(handle);
    if (!f)
        return std::nullopt;
    Status s;
    const long at = std::ftell(f->file.get());
    s.position = at < 0 ? 0 : uint32_t(at);
    std::error_code e;
    const uintmax_t size = std::filesystem::file_size(f->host, e);
    s.size = e ? 0 : uint32_t(std::min<uintmax_t>(size, 0xffffffffu));
    s.access = f->access;
    fileTime(handle, s.time, s.date);
    s.name = f->nul ? "NUL" : text::toUpper(f->host.filename().string());
    s.drive = _folder.empty() ? 'C' : _folder[0];
    return s;
}

int Files::duplicate(int handle) {
    const OpenFile *f = find(handle);
    if (!f)
        return -kBadHandle;
    const int to = freeHandle();
    if (to < 0)
        return to;
    _open[to] = *f;
    return to;
}

int Files::duplicateTo(int handle, int to) {
    const OpenFile *f = find(handle);
    if (!f || to < 0 || to >= kEndHandle)
        return -kBadHandle;
    if (to != handle)
        _open[to] = *f;
    return 0;
}

int Files::fileTime(int handle, uint16_t &time, uint16_t &date) const {
    const OpenFile *f = find(handle);
    if (!f)
        return -kBadHandle;
    std::error_code ec;
    const auto when = stdfs::last_write_time(f->host, ec);
    if (ec)
        return -kAccessDenied;
    dosTime(when, time, date);
    return 0;
}

int Files::setFileTime(int handle, uint16_t time, uint16_t date) {
    const OpenFile *f = find(handle);
    if (!f)
        return -kBadHandle;
    std::fflush(f->file.get());
    std::error_code ec;
    stdfs::last_write_time(f->host, hostTime(time, date), ec);
    return ec ? -kAccessDenied : 0;
}

int Files::remove(const std::string &path) const {
    const auto host = hostPath(path, true);
    std::error_code ec;
    if (!host || !stdfs::is_regular_file(*host, ec))
        return -kFileNotFound;
    return stdfs::remove(*host, ec) ? 0 : -kAccessDenied;
}

int Files::rename(const std::string &from, const std::string &to) const {
    const auto source = hostPath(from, true);
    const auto destination = hostPath(to, true);
    std::error_code ec;
    if (!source || !stdfs::exists(*source, ec))
        return -kFileNotFound;
    if (!destination || stdfs::exists(*destination, ec))
        return -kAccessDenied;
    stdfs::rename(*source, *destination, ec);
    return ec ? -kAccessDenied : 0;
}

int Files::makeFolder(const std::string &path) const {
    const auto host = hostPath(path, true);
    std::error_code ec;
    if (!host)
        return -kPathNotFound;
    if (stdfs::exists(*host, ec))
        return -kAccessDenied;
    return stdfs::create_directory(*host, ec) ? 0 : -kPathNotFound;
}

int Files::removeFolder(const std::string &path) {
    const std::string whole = fullPath(path);
    if (whole + "\\" == _folder || whole == _folder)
        return -kCurrentFolder;
    const auto host = hostPath(whole, true);
    std::error_code ec;
    if (!host || !stdfs::is_directory(*host, ec))
        return -kPathNotFound;
    if (!stdfs::is_empty(*host, ec))
        return -kAccessDenied;
    return stdfs::remove(*host, ec) ? 0 : -kAccessDenied;
}

int Files::attributes(const std::string &path, uint8_t &attributes) const {
    if (namesNul(fullPath(path))) { // a device, there in every folder *(inferred)*
        attributes = 0;
        return 0;
    }
    const auto host = hostPath(path, false);
    std::error_code ec;
    if (!host || !stdfs::exists(*host, ec))
        return -kFileNotFound;
    if (stdfs::is_directory(*host, ec)) {
        attributes = kFolder;
        return 0;
    }
    const bool writable = (stdfs::status(*host, ec).permissions() & stdfs::perms::owner_write) != stdfs::perms::none;
    attributes = uint8_t(writable ? kArchive : kArchive | kReadOnly);
    return 0;
}

bool Files::matches(std::string_view name, std::string_view pattern) {
    const std::string n = padded(text::toUpper(name));
    const std::string p = padded(text::toUpper(pattern));
    for (size_t i = 0; i < 11; ++i)
        if (p[i] != '?' && p[i] != n[i])
            return false;
    return true;
}

std::vector<Files::Found> Files::list(std::string_view pattern, uint8_t attributes) const {
    const std::string whole = fullPath(pattern);
    const size_t slash = whole.rfind('\\');
    const std::string folder = whole.substr(0, slash + 1);
    const std::string names = whole.substr(slash + 1);
    std::vector<stdfs::path> paths;
    if (listedFolders)
        paths = listedFolders(folder);
    else if (const auto path = mapPath ? mapPath(folder, false) : std::nullopt)
        paths = {*path};
    std::vector<Found> found;
    std::error_code ec;
    std::erase_if(paths, [&ec](const stdfs::path &path) { return !stdfs::is_directory(path, ec); });
    for (const stdfs::path &path : paths) {
        for (const auto &entry : stdfs::directory_iterator(path, ec)) {
            const std::string name = text::toUpper(entry.path().filename().string());
            if (!isDosName(name) || !matches(name, names))
                continue;
            if (std::ranges::any_of(found, [&name](const Found &f) { return f.name == name; }))
                continue; // the first folder's wins
            Found f;
            f.name = name;
            const bool isFolder = entry.is_directory(ec);
            if (isFolder && !(attributes & kFolder))
                continue;
            if (isFolder) {
                f.attributes = kFolder;
            } else {
                const bool writable =
                    (entry.status(ec).permissions() & stdfs::perms::owner_write) != stdfs::perms::none;
                f.attributes = uint8_t(writable ? kArchive : kArchive | kReadOnly);
                f.size = uint32_t(std::min<uintmax_t>(entry.file_size(ec), 0xffffffffu));
            }
            dosTime(entry.last_write_time(ec), f.time, f.date);
            found.push_back(f);
        }
    }
    std::ranges::stable_sort(found, {}, &Found::name);
    // A folder but the top one has "." and "..", first, for a pattern
    // that matches any name *(inferred)*.
    if ((attributes & kFolder) && folder.size() > 3 && !paths.empty() && padded(names) == std::string(11, '?')) {
        Found up;
        up.attributes = kFolder;
        up.date = 1 << 5 | 1;
        up.name = "..";
        found.insert(found.begin(), up);
        up.name = ".";
        found.insert(found.begin(), up);
    }
    return found;
}

void Files::sync(SavedState &s) {
    s.part("files");
    s.io(_folder);
    // The files as they're shared: each once, with its handles.
    std::vector<std::shared_ptr<std::FILE>> files;
    std::vector<int32_t> handles;
    std::vector<uint32_t> fileOf;
    for (const auto &[handle, f] : _open) {
        auto at = std::find(files.begin(), files.end(), f.file);
        if (at == files.end())
            at = files.insert(files.end(), f.file);
        handles.push_back(handle);
        fileOf.push_back(uint32_t(at - files.begin()));
    }
    uint32_t count = uint32_t(files.size());
    s.io(count);
    std::vector<OpenFile> made(s.isLoading() ? std::min<uint32_t>(count, kEndHandle) : 0);
    for (uint32_t i = 0; i < count && !s.error(); ++i) {
        OpenFile f;
        int64_t position = 0;
        if (!s.isLoading()) {
            const auto handle = size_t(std::find(fileOf.begin(), fileOf.end(), i) - fileOf.begin());
            f = _open.at(handles[handle]);
            position = std::ftell(f.file.get());
        }
        s.io(f.path);
        s.io(f.access);
        s.io(position);
        if (!s.isLoading())
            continue;
        if (i >= made.size() || f.access < kRead || f.access > kReadWrite || position < 0) {
            s.fail("a file open in a way DOS hasn't");
            break;
        }
        f.nul = namesNul(f.path);
        const std::optional<stdfs::path> host = hostFor(f.path, f.access != kRead);
        std::FILE *file =
            host ? std::fopen(host->string().c_str(), f.nul || f.access != kRead ? "r+b" : "rb") : nullptr;
        if (!file) {
            s.fail("the program had " + f.path + " open, which isn't there now");
            break;
        }
        f.host = *host;
        f.file.reset(file, FileCloser{});
        if (std::fseek(file, long(position), SEEK_SET) != 0) {
            s.fail("the program had " + f.path + " open past where it ends now");
            break;
        }
        made[i] = std::move(f);
    }
    s.io(handles);
    s.io(fileOf);
    if (!s.isLoading() || s.error())
        return;
    if (handles.size() != fileOf.size()) {
        s.fail("open files that don't add up");
        return;
    }
    _open.clear();
    for (size_t i = 0; i < handles.size(); ++i) {
        if (handles[i] < 0 || handles[i] >= kEndHandle || fileOf[i] >= made.size() || _open.contains(handles[i])) {
            s.fail("open files that don't add up");
            _open.clear();
            return;
        }
        _open[handles[i]] = made[fileOf[i]];
    }
}

} // namespace reluva::dos
