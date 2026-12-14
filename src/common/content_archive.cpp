// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_archive.h"

#include <archive.h>
#include <archive_entry.h>

#ifndef _WIN32
#include <locale.h>
#ifdef __APPLE__
#include <xlocale.h>
#endif
#endif

#include <array>
#include <fstream>
#include <memory>
#include <string_view>

namespace reluva {

namespace {

std::string utf8(const std::filesystem::path &path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

std::string why(archive *a) {
    const char *text = archive_error_string(a);
    return text ? text : "it can't be read";
}

struct ArchiveFree {
    void operator()(archive *a) const { archive_read_free(a); }
};

// libarchive turns 7-Zip's UTF-16 names into the locale's charset, which
// fails for any name outside ASCII in the "C" locale programs start in.
// UTF-8 for this thread only, while it reads; Windows keeps them wide.
class Utf8Names {
public:
    Utf8Names() {
#ifndef _WIN32
        for (const char *name : {"C.UTF-8", "en_US.UTF-8", "UTF-8"})
            if ((_utf8 = newlocale(LC_CTYPE_MASK, name, nullptr)))
                break;
        if (_utf8)
            _was = uselocale(_utf8);
#endif
    }
    ~Utf8Names() {
#ifndef _WIN32
        if (_utf8) {
            uselocale(_was);
            freelocale(_utf8);
        }
#endif
    }
    Utf8Names(const Utf8Names &) = delete;
    Utf8Names &operator=(const Utf8Names &) = delete;

private:
#ifndef _WIN32
    locale_t _utf8 = nullptr;
    locale_t _was = nullptr;
#endif
};

} // namespace

ContentArchiveFormat contentArchiveFormat(const std::filesystem::path &path) {
    std::array<char, 8> head{};
    std::ifstream in(path, std::ios::binary);
    in.read(head.data(), head.size());
    const std::string_view got(head.data(), static_cast<size_t>(in.gcount()));
    if (got.starts_with(std::string_view("7z\xBC\xAF\x27\x1C", 6)))
        return ContentArchiveFormat::k7Zip;
    // RAR 1.5 to 4 has 0 after these, RAR 5 has 1 0.
    if (got.starts_with(std::string_view("Rar!\x1A\x07", 6)))
        return ContentArchiveFormat::kRar;
    return ContentArchiveFormat::kOther;
}

Error ContentArchive::open(const std::filesystem::path &path, size_t maxFiles, uint64_t maxFileBytes,
                           uint64_t maxTotalBytes) {
    _path = path;
    _maxFiles = maxFiles;
    _maxFileBytes = maxFileBytes;
    _maxTotalBytes = maxTotalBytes;
    std::vector<Entry> listed;
    if (Error e = pass(nullptr, maxFiles, maxFileBytes, maxTotalBytes, listed))
        return e;
    _entries = std::move(listed);
    return Error::success();
}

Error ContentArchive::read(const std::function<Error(size_t, std::vector<uint8_t> &)> &each) const {
    std::vector<Entry> listed;
    return pass(&each, _maxFiles, _maxFileBytes, _maxTotalBytes, listed);
}

Error ContentArchive::pass(const std::function<Error(size_t, std::vector<uint8_t> &)> *each, size_t maxFiles,
                           uint64_t maxFileBytes, uint64_t maxTotalBytes, std::vector<Entry> &listed) const {
    const std::string where = utf8(_path.filename());
    const Utf8Names names;
    std::unique_ptr<archive, ArchiveFree> a(archive_read_new());
    if (!a)
        return Error::fail("Can't read " + where);
    // Only these two: anything else in a package goes to the zip reader, which refuses it.
    archive_read_support_format_7zip(a.get());
    archive_read_support_format_rar(a.get());
    archive_read_support_format_rar5(a.get());
#ifdef _WIN32
    const int opened = archive_read_open_filename_w(a.get(), _path.c_str(), 64 * 1024);
#else
    const int opened = archive_read_open_filename(a.get(), _path.c_str(), 64 * 1024);
#endif
    if (opened != ARCHIVE_OK)
        return Error::fail("Can't read " + where + ": " + why(a.get()));
    // Folders count too, so a package of nothing but folders can't run on.
    size_t seen = 0;
    uint64_t total = 0;
    std::array<uint8_t, 64 * 1024> chunk{};
    for (;;) {
        archive_entry *entry = nullptr;
        const int next = archive_read_next_header(a.get(), &entry);
        if (next == ARCHIVE_EOF)
            break;
        // A warning is something the reader passed over: a package is read whole or not at all.
        if (next != ARCHIVE_OK && archive_read_has_encrypted_entries(a.get()) > 0)
            return Error::fail(where + " is protected by a password, which Reluva can't unpack");
        if (next != ARCHIVE_OK)
            return Error::fail("Can't read " + where + ": " + why(a.get()));
        if (++seen > maxFiles)
            return Error::fail(where + " has more than " + std::to_string(maxFiles) + " files");
        const char *stored = archive_entry_pathname_utf8(entry);
        if (!stored || !*stored)
            return Error::fail(where + " has a file whose name can't be read");
        const std::string name = stored;
        if (archive_entry_is_encrypted(entry))
            return Error::fail(where + " is protected by a password, which Reluva can't unpack");
        const auto type = archive_entry_filetype(entry);
        if (type == AE_IFDIR)
            continue;
        if (type != AE_IFREG || archive_entry_hardlink(entry))
            return Error::fail(where + ": " + name + " is a link or another kind of file that isn't plain data");
        if (!archive_entry_size_is_set(entry) || archive_entry_size(entry) < 0)
            return Error::fail(where + ": the size of " + name + " isn't stored");
        const auto size = static_cast<uint64_t>(archive_entry_size(entry));
        if (size > maxFileBytes)
            return Error::fail(where + ": " + name + " is too large to unpack");
        if (size > maxTotalBytes - total)
            return Error::fail(where + " is too large to unpack");
        total += size;
        const size_t index = listed.size();
        // Read again to unpack, it has to be the package open() checked.
        if (each && (index >= _entries.size() || _entries[index].name != name || _entries[index].size != size))
            return Error::fail(where + " has changed since it was checked");
        listed.push_back({name, size});
        std::vector<uint8_t> bytes;
        if (each)
            bytes.reserve(size);
        uint64_t got = 0;
        for (;;) {
            const la_ssize_t n = archive_read_data(a.get(), chunk.data(), chunk.size());
            if (n < 0)
                return Error::fail("Can't unpack " + name + " from " + where + ": " + why(a.get()));
            if (n == 0)
                break;
            // Data past the size it says is refused, so the limits hold whatever the package claims.
            if (static_cast<uint64_t>(n) > size - got)
                return Error::fail(where + ": " + name + " is longer than it says");
            if (each)
                bytes.insert(bytes.end(), chunk.begin(), chunk.begin() + n);
            got += static_cast<uint64_t>(n);
        }
        if (got != size)
            return Error::fail(where + ": " + name + " is shorter than it says");
        if (each)
            if (Error e = (*each)(index, bytes))
                return e;
    }
    if (each && listed.size() != _entries.size())
        return Error::fail(where + " has changed since it was checked");
    return Error::success();
}

} // namespace reluva
