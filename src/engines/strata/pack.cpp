// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/pack.h"

#include "common/fs.h"
#include "common/save_replace.h"
#include "common/zip.h"
#include "engines/strata/project.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <span>
#include <system_error>

namespace reluva::strata {

namespace {

namespace stdfs = std::filesystem;

constexpr uint32_t kLocalSig = 0x04034b50;
constexpr uint32_t kCentralSig = 0x02014b50;
constexpr uint32_t kEndSig = 0x06054b50;
constexpr uint16_t kVersion = 20; // 2.0: what stored files and folders need
constexpr uint16_t kUtf8Names = 1 << 11;
constexpr uint16_t kDate = (1 << 5) | 1; // 1 January 1980, the first day a zip archive can say

void put16(std::vector<uint8_t> &out, uint16_t v) {
    out.push_back(uint8_t(v));
    out.push_back(uint8_t(v >> 8));
}

void put32(std::vector<uint8_t> &out, uint32_t v) {
    put16(out, uint16_t(v));
    put16(out, uint16_t(v >> 16));
}

// Whether `name` has a character beyond ASCII: zip tools read names as code page 437 unless told they're UTF-8.
bool beyondAscii(const std::string &name) {
    return std::any_of(name.begin(), name.end(), [](char c) { return static_cast<unsigned char>(c) >= 0x80; });
}

bool readWhole(const stdfs::path &file, std::vector<uint8_t> &out) {
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    if (!in)
        return false;
    const std::streamoff size = in.tellg();
    if (size < 0 || uint64_t(size) > kMaxPackBytes)
        return false;
    out.resize(size_t(size));
    in.seekg(0);
    return size == 0 || bool(in.read(reinterpret_cast<char *>(out.data()), size));
}

} // namespace

Error writeZip(const std::filesystem::path &out, const std::vector<PackFile> &files) {
    if (files.size() > kMaxPackFiles)
        return Error::fail("more than " + std::to_string(kMaxPackFiles) + " files to pack");
    uint64_t total = 0;
    for (const PackFile &f : files)
        total += f.bytes.size() + f.name.size();
    if (total > kMaxPackBytes)
        return Error::fail("more than " + std::to_string(kMaxPackBytes >> 20) + " MiB to pack");

    std::vector<uint8_t> zip;
    std::vector<uint8_t> central;
    for (const PackFile &f : files) {
        if (f.name.empty() || f.name.size() > 0xffff)
            return Error::fail("a file to pack has no name, or one too long");
        const uint32_t crc = crc32(f.bytes.data(), f.bytes.size());
        const uint32_t size = uint32_t(f.bytes.size());
        const uint16_t flags = beyondAscii(f.name) ? kUtf8Names : 0;
        const uint32_t at = uint32_t(zip.size());
        for (std::vector<uint8_t> *header : {&zip, &central}) {
            const bool local = header == &zip;
            put32(*header, local ? kLocalSig : kCentralSig);
            if (!local)
                put16(*header, kVersion); // made by
            put16(*header, kVersion);     // needed
            put16(*header, flags);
            put16(*header, 0); // stored
            put16(*header, 0); // midnight
            put16(*header, kDate);
            put32(*header, crc);
            put32(*header, size);
            put32(*header, size);
            put16(*header, uint16_t(f.name.size()));
            put16(*header, 0); // no extra field
            if (!local) {
                put16(*header, 0); // no comment
                put16(*header, 0); // disk 0
                put16(*header, 0); // internal attributes
                put32(*header, 0); // external attributes
                put32(*header, at);
            }
            header->insert(header->end(), f.name.begin(), f.name.end());
        }
        zip.insert(zip.end(), f.bytes.begin(), f.bytes.end());
    }
    const uint32_t centralAt = uint32_t(zip.size());
    zip.insert(zip.end(), central.begin(), central.end());
    put32(zip, kEndSig);
    put16(zip, 0); // this disk
    put16(zip, 0); // the central directory's
    put16(zip, uint16_t(files.size()));
    put16(zip, uint16_t(files.size()));
    put32(zip, uint32_t(central.size()));
    put32(zip, centralAt);
    put16(zip, 0); // no comment
    if (!replaceSaveFile(out, std::span(zip.data(), zip.size())))
        return Error::fail(out.string() + " can't be written");
    return Error::success();
}

Error packFiles(const std::filesystem::path &dir, std::vector<PackFile> &out) {
    out.clear();
    std::error_code ec;
    if (!stdfs::is_regular_file(dir / kProjectFile, ec))
        return Error::fail(std::string("no ") + kProjectFile + " in " + dir.string());
    uint64_t total = 0;
    stdfs::recursive_directory_iterator it(dir, ec);
    if (ec)
        return Error::fail(dir.string() + " can't be read");
    for (const stdfs::recursive_directory_iterator end; it != end; it.increment(ec)) {
        if (ec)
            return Error::fail(dir.string() + " can't be read");
        const stdfs::path relative = it->path().lexically_relative(dir);
        const std::string first = relative.begin()->string();
        const std::string name = relative.filename().string();
        const bool skipped =
            (name.size() > 0 && name[0] == '.') ||
            (it.depth() == 0 && (fs::toLower(first) == kPrefabsFolder || fs::toLower(first) == kBackupsFolder ||
                                 fs::toLower(first) == kTracingFolder));
        if (it->is_directory(ec)) {
            // A folder linked from elsewhere isn't the project's; a hidden one is a tool's.
            if (skipped || it->is_symlink(ec))
                it.disable_recursion_pending();
            continue;
        }
        if (skipped || !it->is_regular_file(ec) || fs::toLower(relative.extension().string()) == kPackExtension)
            continue;
        PackFile f;
        f.name = relative.generic_string();
        if (!readWhole(it->path(), f.bytes))
            return Error::fail(it->path().string() + " can't be read");
        total += f.bytes.size();
        if (out.size() >= kMaxPackFiles || total > kMaxPackBytes)
            return Error::fail(dir.string() + " holds more than a pack can: " + std::to_string(kMaxPackFiles) +
                               " files, or " + std::to_string(kMaxPackBytes >> 20) + " MiB");
        out.push_back(std::move(f));
    }
    std::stable_sort(out.begin(), out.end(), [](const PackFile &a, const PackFile &b) { return a.name < b.name; });
    return Error::success();
}

Error writePack(const std::filesystem::path &dir, const std::filesystem::path &out, size_t *count) {
    std::vector<PackFile> files;
    if (Error e = packFiles(dir, files))
        return e;
    if (Error e = writeZip(out, files))
        return e;
    if (count)
        *count = files.size();
    return Error::success();
}

Error findPack(const std::filesystem::path &dir, std::filesystem::path &pack) {
    pack.clear();
    std::vector<stdfs::path> found;
    std::error_code ec;
    for (stdfs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(ec) && fs::toLower(it->path().extension().string()) == kPackExtension)
            found.push_back(it->path());
    std::stable_sort(found.begin(), found.end(), [](const stdfs::path &a, const stdfs::path &b) { return a < b; });
    if (found.size() > 1) {
        std::string names;
        for (const stdfs::path &p : found)
            names += (names.empty() ? "" : ", ") + p.filename().string();
        return Error::fail(dir.string() + " holds more than one pack (" + names +
                           "): a game's folder holds one, so give each its own");
    }
    if (!found.empty())
        pack = found.front();
    return Error::success();
}

Error unpack(const std::filesystem::path &pack, const std::filesystem::path &into) {
    ZipArchive zip;
    if (Error e = zip.open(pack))
        return e;
    const std::string where = pack.filename().string();
    if (!zip.entry(kProjectFile))
        return Error::fail(where + " holds no " + kProjectFile + ": it isn't a Strata game's pack");
    if (zip.entries().size() > kMaxPackFiles)
        return Error::fail(where + " holds more than " + std::to_string(kMaxPackFiles) + " files");
    uint64_t total = 0;
    for (const ZipArchive::Entry &e : zip.entries()) {
        total += e.size;
        if (!fs::pathInside(into, e.name) || e.name.front() == '/')
            return Error::fail(where + " holds a file named " + e.name + ", which would be put outside its folder");
    }
    if (total > kMaxPackBytes)
        return Error::fail(where + " unpacks to more than " + std::to_string(kMaxPackBytes >> 20) + " MiB");

    std::error_code ec;
    if (!into.parent_path().empty())
        stdfs::create_directories(into.parent_path(), ec);
    if (!stdfs::create_directory(into, ec))
        return Error::fail(into.string() + (ec ? " can't be made" : " is there already"));
    const auto fail = [&](std::string message) {
        std::error_code ignored;
        stdfs::remove_all(into, ignored);
        return Error::fail(std::move(message));
    };
    for (const ZipArchive::Entry &e : zip.entries()) {
        std::vector<uint8_t> bytes;
        if (Error err = zip.read(e, bytes))
            return fail(err.message);
        const stdfs::path file = *fs::pathInside(into, e.name);
        stdfs::create_directories(file.parent_path(), ec);
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        if (!bytes.empty())
            out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        out.close();
        if (ec || !out)
            return fail(file.string() + " can't be written");
    }
    return Error::success();
}

UnpackedPack::~UnpackedPack() {
    close();
}

void UnpackedPack::close() {
    if (_root.empty())
        return;
    std::error_code ec;
    stdfs::remove_all(_root, ec);
    _root.clear();
    _dir.clear();
}

Error UnpackedPack::open(const std::filesystem::path &pack) {
    close();
    std::error_code ec;
    const stdfs::path temp = stdfs::temp_directory_path(ec);
    if (ec)
        return Error::fail("there's no temporary folder to unpack " + pack.filename().string() + " in");
    // A name no one else is using, made by this call and so no one else's: the clock tells tries apart, but
    // the folder being made new is what makes it safe.
    const auto now = uint64_t(std::chrono::steady_clock::now().time_since_epoch().count());
    for (int i = 0; i < 100; ++i) {
        const stdfs::path dir = temp / ("reluva-strata-" + std::to_string(now) + "-" + std::to_string(i));
        if (!stdfs::create_directory(dir, ec)) {
            if (!ec || ec == std::errc::file_exists)
                continue;
            return Error::fail(dir.string() + " can't be made");
        }
        stdfs::permissions(dir, stdfs::perms::owner_all, stdfs::perm_options::replace, ec);
        const stdfs::path game = dir / "game";
        if (Error e = unpack(pack, game)) {
            stdfs::remove_all(dir, ec);
            return e;
        }
        _root = dir;
        _dir = game;
        return Error::success();
    }
    return Error::fail("no folder could be made in " + temp.string() + " to unpack " + pack.filename().string());
}

Error loadProject(const std::filesystem::path &dir, Project &project, UnpackedPack &unpacked) {
    if (Error e = Project::load(dir, project))
        return e;
    if (project.pack.empty())
        return Error::success();
    const std::filesystem::path pack = project.pack;
    if (Error e = unpacked.open(pack))
        return e;
    if (Error e = Project::load(unpacked.dir(), project))
        return Error::fail(pack.filename().string() + ": " + e.message);
    project.pack = pack;
    return Error::success();
}

} // namespace reluva::strata
