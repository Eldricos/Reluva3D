// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_archive.h"

#include "common/ea_car_installer.h"
#include "common/inno.h"
#include "common/nsis.h"

// On Windows archive.h brings in windows.h, whose min and max macros the
// (std::min) and (std::max) calls below step around.
#include <archive.h>
#include <archive_entry.h>

#ifndef _WIN32
#include <locale.h>
#ifdef __APPLE__
#include <xlocale.h>
#endif
#endif

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <optional>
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

// The package's bytes from where it starts in its file, as libarchive
// reads them: a self-extracting package's program is never seen.
struct PackageStream {
    std::ifstream in;
    uint64_t offset = 0;
    std::array<char, 64 * 1024> buffer;

    static la_ssize_t read(archive *, void *data, const void **out) {
        auto &self = *static_cast<PackageStream *>(data);
        self.in.read(self.buffer.data(), static_cast<std::streamsize>(self.buffer.size()));
        *out = self.buffer.data();
        return static_cast<la_ssize_t>(self.in.gcount());
    }

    static la_int64_t seek(archive *, void *data, la_int64_t to, int whence) {
        auto &self = *static_cast<PackageStream *>(data);
        self.in.clear();
        if (whence == SEEK_SET)
            self.in.seekg(static_cast<std::streamoff>(self.offset) + to, std::ios::beg);
        else
            self.in.seekg(to, whence == SEEK_CUR ? std::ios::cur : std::ios::end);
        const std::streamoff at = self.in.tellg();
        if (!self.in || at < static_cast<std::streamoff>(self.offset))
            return ARCHIVE_FATAL;
        return at - static_cast<std::streamoff>(self.offset);
    }

    static la_int64_t skip(archive *a, void *data, la_int64_t count) {
        auto &self = *static_cast<PackageStream *>(data);
        self.in.clear();
        const std::streamoff from = self.in.tellg();
        return seek(a, data, from - static_cast<std::streamoff>(self.offset) + count, SEEK_SET) < 0 ? 0 : count;
    }
};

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

namespace {

ContentArchiveFormat formatOf(std::string_view head) {
    if (head.starts_with(std::string_view("7z\xBC\xAF\x27\x1C", 6)))
        return ContentArchiveFormat::k7Zip;
    // RAR 1.5 to 4 has 0 after these, RAR 5 has 1 0.
    if (head.starts_with(std::string_view("Rar!\x1A\x07", 6)))
        return ContentArchiveFormat::kRar;
    return ContentArchiveFormat::kOther;
}

uint32_t le32(const char *p) {
    return static_cast<uint32_t>(static_cast<uint8_t>(p[0])) | static_cast<uint32_t>(static_cast<uint8_t>(p[1])) << 8 |
           static_cast<uint32_t>(static_cast<uint8_t>(p[2])) << 16 |
           static_cast<uint32_t>(static_cast<uint8_t>(p[3])) << 24;
}

uint16_t le16(const char *p) {
    return static_cast<uint16_t>(static_cast<uint8_t>(p[0]) | static_cast<uint8_t>(p[1]) << 8);
}

bool readAt(std::ifstream &in, uint64_t at, char *out, size_t size) {
    in.clear();
    in.seekg(static_cast<std::streamoff>(at));
    in.read(out, static_cast<std::streamsize>(size));
    return static_cast<size_t>(in.gcount()) == size;
}

// Where a PE image's sections end in its file (Microsoft's PE/COFF
// specification: the section table after the optional header), or 0 if
// it isn't one.
uint64_t sectionsEnd(std::ifstream &in) {
    std::array<char, 64> dos{};
    if (!readAt(in, 0, dos.data(), dos.size()) || dos[0] != 'M' || dos[1] != 'Z')
        return 0;
    const uint32_t pe = le32(&dos[0x3c]);
    std::array<char, 24> coff{};
    if (!readAt(in, pe, coff.data(), coff.size()) || std::string_view(coff.data(), 4) != std::string_view("PE\0\0", 4))
        return 0;
    const uint16_t sections = le16(&coff[6]);
    std::vector<char> table(static_cast<size_t>(sections) * 40);
    if (!readAt(in, pe + 24 + le16(&coff[20]), table.data(), table.size()))
        return 0;
    uint64_t end = pe + 24 + le16(&coff[20]) + table.size();
    for (uint16_t i = 0; i < sections; ++i) {
        const char *section = &table[static_cast<size_t>(i) * 40];
        end = (std::max)(end, uint64_t(le32(section + 20)) + le32(section + 16));
    }
    return end;
}

// Where an Inno Setup loader's offset table is in its program, found by
// its ID and checked by its CRC: it's among the resources, which can be
// anywhere in the sections.
std::optional<uint64_t> innoTable(std::ifstream &in, uint64_t end) {
    constexpr size_t kStep = 1024 * 1024;
    constexpr size_t kTable = 64; // the larger version's
    std::vector<char> chunk(kStep + kTable);
    for (uint64_t at = 0; at < end; at += kStep) {
        in.clear();
        in.seekg(static_cast<std::streamoff>(at));
        in.read(chunk.data(), static_cast<std::streamsize>((std::min<uint64_t>)(chunk.size(), end - at)));
        const auto size = static_cast<size_t>(in.gcount());
        for (size_t i = 0; i < (std::min)(size, kStep); ++i) {
            const auto *found = static_cast<const char *>(std::memchr(&chunk[i], 'r', (std::min)(size, kStep) - i));
            if (!found)
                break;
            i = static_cast<size_t>(found - chunk.data());
            if (isInnoTable(reinterpret_cast<const uint8_t *>(found), size - i))
                return at + i;
        }
        if (size < (std::min<uint64_t>)(chunk.size(), end - at))
            break;
    }
    return std::nullopt;
}

} // namespace

ContentArchiveKind findContentArchive(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    std::array<char, 8> head{};
    in.read(head.data(), head.size());
    const std::string_view got(head.data(), static_cast<size_t>(in.gcount()));
    if (const auto format = formatOf(got); format != ContentArchiveFormat::kOther)
        return {format, 0};
    const uint64_t end = sectionsEnd(in);
    if (!end)
        return {};
    if (const auto table = innoTable(in, end))
        return {ContentArchiveFormat::kInno, *table};
    if (end == kEaCarTable) {
        std::error_code ec;
        const uint64_t size = std::filesystem::file_size(path, ec);
        std::vector<char> table(64 * 1024);
        in.clear();
        in.seekg(static_cast<std::streamoff>(end));
        in.read(table.data(), static_cast<std::streamsize>(table.size()));
        if (!ec &&
            isEaCarTable(reinterpret_cast<const uint8_t *>(table.data()), static_cast<size_t>(in.gcount()), size))
            return {ContentArchiveFormat::kEaCar, end};
    }
    // Read in steps that overlap by a signature, so one across two is seen.
    constexpr size_t kLook = 1024 * 1024;
    constexpr size_t kStep = 64 * 1024;
    constexpr size_t kSignature = 28; // NSIS's firstheader; 7-Zip's and RAR's are shorter
    std::vector<char> chunk(kStep + kSignature);
    for (uint64_t at = end; at < end + kLook; at += kStep) {
        in.clear();
        in.seekg(static_cast<std::streamoff>(at));
        in.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
        const auto size = static_cast<size_t>(in.gcount());
        for (size_t i = 0; i < (std::min)(size, kStep); ++i) {
            if (const auto format = formatOf(std::string_view(&chunk[i], size - i));
                format != ContentArchiveFormat::kOther)
                return {format, at + i};
            if ((at + i) % 512 == 0 && isNsisHeader(reinterpret_cast<const uint8_t *>(&chunk[i]), size - i))
                return {ContentArchiveFormat::kNsis, at + i};
        }
        if (size < chunk.size())
            break;
    }
    return {ContentArchiveFormat::kProgram, 0};
}

Error ContentArchive::open(const std::filesystem::path &path, size_t maxFiles, uint64_t maxFileBytes,
                           uint64_t maxTotalBytes, uint64_t offset) {
    _path = path;
    _offset = offset;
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
    PackageStream stream{std::ifstream(_path, std::ios::binary), _offset, {}};
    stream.in.seekg(static_cast<std::streamoff>(_offset));
    if (!stream.in)
        return Error::fail("Can't read " + where);
    archive_read_set_callback_data(a.get(), &stream);
    archive_read_set_read_callback(a.get(), PackageStream::read);
    archive_read_set_seek_callback(a.get(), PackageStream::seek);
    archive_read_set_skip_callback(a.get(), PackageStream::skip);
    const int opened = archive_read_open1(a.get());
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
