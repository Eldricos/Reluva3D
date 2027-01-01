// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_package.h"

#include "common/content_archive.h"
#include "common/content_identity.h"
#include "common/content_names.h"
#include "common/content_read.h"
#include "common/mod_catalog.h"
#include "common/ea_car_installer.h"
#include "common/inno.h"
#include "common/nsis.h"
#include "common/zip.h"

#include <algorithm>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace reluva {

namespace {

std::string utf8(const std::filesystem::path &path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

// A file of a package, whatever kind of package it is.
struct PackageEntry {
    std::string name; // as stored
    uint64_t size = 0;
};

// A .zip, an NSIS, Inno Setup or EA car installer through Reluva's own readers, a 7-Zip or RAR
// package through libarchive: decided by its first bytes, as names often
// don't say.
class PackageSource {
public:
    Error open(const std::filesystem::path &package, const ContentPackageLimits &limits) {
        const ContentArchiveKind kind = findContentArchive(package);
        switch (kind.format) {
        case ContentArchiveFormat::k7Zip:
        case ContentArchiveFormat::kRar:
            _reader = Reader::kLibarchive;
            if (Error e = _archive.open(package, limits.files, limits.fileBytes, limits.totalBytes, kind.offset))
                return e;
            for (const auto &entry : _archive.entries())
                _entries.push_back({entry.name, entry.size});
            return Error::success();
        case ContentArchiveFormat::kNsis:
            _reader = Reader::kNsis;
            if (Error e = _nsis.open(package, kind.offset, limits.files, limits.fileBytes, limits.totalBytes))
                return e;
            for (const auto &file : _nsis.files())
                _entries.push_back({file.name, file.size});
            return Error::success();
        case ContentArchiveFormat::kInno:
            _reader = Reader::kInno;
            if (Error e = _inno.open(package, kind.offset, limits.files, limits.fileBytes, limits.totalBytes))
                return e;
            for (const auto &file : _inno.files())
                _entries.push_back({file.name, file.size});
            return Error::success();
        case ContentArchiveFormat::kEaCar:
            _reader = Reader::kEaCar;
            if (Error e = _eaCar.open(package, limits.files, limits.fileBytes, limits.totalBytes))
                return e;
            for (const auto &file : _eaCar.files())
                _entries.push_back({file.name, file.size});
            return Error::success();
        case ContentArchiveFormat::kOther:
        case ContentArchiveFormat::kProgram:
            break;
        }
        if (Error e = _zip.open(package)) {
            if (kind.format == ContentArchiveFormat::kProgram)
                return Error::fail(utf8(package.filename()) +
                                   " is a program with no package in it that Reluva can read, and Reluva never "
                                   "runs a mod's programs");
            return e;
        }
        for (const auto &entry : _zip.entries())
            _entries.push_back({entry.name, entry.size});
        return Error::success();
    }

    const std::vector<PackageEntry> &entries() const { return _entries; }
    // An installer refuses two files in one place as it's read.
    const std::vector<std::string> &repeated() const { return _reader == Reader::kZip ? _zip.repeated() : _none; }

    // The bytes of each of `wanted` (indexes into entries()), in the package's order.
    Error read(const std::vector<bool> &wanted,
               const std::function<Error(size_t, std::vector<uint8_t> &)> &each) const {
        const auto some = [&](size_t index, std::vector<uint8_t> &bytes) {
            return wanted[index] ? each(index, bytes) : Error::success();
        };
        if (_reader == Reader::kLibarchive)
            return _archive.read(some);
        if (_reader == Reader::kNsis)
            return _nsis.read(some);
        if (_reader == Reader::kInno)
            return _inno.read(some);
        if (_reader == Reader::kEaCar)
            return _eaCar.read(some);
        for (size_t i = 0; i < _entries.size(); ++i) {
            if (!wanted[i])
                continue;
            std::vector<uint8_t> bytes;
            if (Error e = _zip.read(_zip.entries()[i], bytes))
                return e;
            if (Error e = each(i, bytes))
                return e;
        }
        return Error::success();
    }

private:
    enum class Reader { kZip, kLibarchive, kNsis, kInno, kEaCar };

    Reader _reader = Reader::kZip;
    ZipArchive _zip;
    ContentArchive _archive;
    NsisInstaller _nsis;
    InnoInstaller _inno;
    EaCarInstaller _eaCar;
    std::vector<PackageEntry> _entries;
    std::vector<std::string> _none;
};

// A file to unpack: its entry, and its name in the mod's folder ('/' separated).
struct PackageFile {
    size_t index = 0; // in PackageSource::entries()
    const PackageEntry *entry = nullptr;
    std::string name;
};

std::string slashes(std::string name) {
    std::replace(name.begin(), name.end(), '\\', '/');
    return name;
}

// The names `files` would have in the mod's folder, as content names that
// can all be written: no two the same ignoring case, and no file where
// another's folder is.
Error checkNames(const std::string &where, const std::vector<PackageFile> &files, const ContentPackageLimits &limits) {
    std::set<std::string> names;
    for (const auto &file : files) {
        if (!validContentName(file.name) || isContentStageName(file.name))
            return Error::fail(where + " has a file that can't be unpacked safely: " + file.entry->name);
        if (std::count(file.name.begin(), file.name.end(), '/') > limits.depth)
            return Error::fail(where + ": " + file.entry->name + " is in too many folders");
        if (!names.insert(normalizeArchiveName(file.name)).second)
            return Error::fail(where + " has two files named " + file.name + ", ignoring case");
    }
    for (const auto &name : names)
        for (auto slash = name.find('/'); slash != std::string::npos; slash = name.find('/', slash + 1))
            if (names.count(name.substr(0, slash)))
                return Error::fail(where + " has " + name.substr(0, slash) + " as both a file and a folder");
    return Error::success();
}

Error plan(const PackageSource &zip, const std::filesystem::path &package, const ContentPackageLimits &limits,
           const std::map<std::string, std::string> *placement, ContentPackageInfo &info,
           std::vector<PackageFile> &files) {
    const std::string where = utf8(package.filename());
    if (!zip.repeated().empty())
        return Error::fail(where + " has two files named " + zip.repeated().front() + ", ignoring case");
    const auto &entries = zip.entries();
    if (entries.empty())
        return Error::fail(where + " has no files");
    if (entries.size() > limits.files)
        return Error::fail(where + " has more than " + std::to_string(limits.files) + " files");
    ContentPackageInfo next;
    std::vector<PackageFile> found;
    for (size_t i = 0; i < entries.size(); ++i) {
        const auto &entry = entries[i];
        if (entry.size > limits.fileBytes)
            return Error::fail(where + ": " + entry.name + " is too large to unpack");
        if (entry.size > limits.totalBytes - next.bytes)
            return Error::fail(where + " is too large to unpack");
        next.bytes += entry.size;
        found.push_back({i, &entry, slashes(entry.name)});
    }
    if (Error e = checkNames(where, found, limits))
        return e;
    // One folder holding everything is the package's wrapping, not the mod's.
    const std::string first = found.front().name.substr(0, found.front().name.find('/') + 1);
    const bool wrapped = !first.empty() && first.back() == '/' && std::all_of(found.begin(), found.end(), [&](auto &f) {
        return normalizeArchiveName(f.name.substr(0, first.size())) == normalizeArchiveName(first);
    });
    for (const auto &file : found)
        next.names.push_back(file.name);
    if (wrapped) {
        next.wrapper = first.substr(0, first.size() - 1);
        for (auto &file : found)
            file.name.erase(0, first.size());
    }
    next.files = found.size();
    next.manifest = std::any_of(found.begin(), found.end(), [](auto &f) { return isContentManifestName(f.name); });
    next.name = wrapped ? next.wrapper : utf8(package.stem());
    if (placement) {
        // Placed by the names the package has, its wrapping too.
        for (size_t i = 0; i < found.size(); ++i)
            found[i].name = next.names[i];
        std::vector<PackageFile> placed;
        for (const auto &file : found)
            if (const auto to = placement->find(file.name); to != placement->end())
                placed.push_back({file.index, file.entry, to->second});
        if (placed.size() != placement->size())
            return Error::fail(where + " isn't the package its files were placed for");
        if (placed.empty())
            return Error::fail(where + ": none of its files was placed");
        if (Error e = checkNames(where, placed, limits))
            return e;
        found = std::move(placed);
        // Its own, at the top of the folder it was laid out from.
        next.manifest = std::any_of(found.begin(), found.end(), [](auto &f) { return isContentManifestName(f.name); });
    }
    info = std::move(next);
    files = std::move(found);
    return Error::success();
}

// A folder name from the mod's: lower case, letters, digits, '.', '-' and '_'.
std::string folderName(std::string_view name) {
    std::string out;
    for (const char c : name) {
        const char lower = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
        const bool plain = (lower >= 'a' && lower <= 'z') || (lower >= '0' && lower <= '9') || lower == '-' ||
                           lower == '_' || (lower == '.' && !out.empty());
        out += plain ? lower : '-';
    }
    return out.empty() || out.front() == '-' ? "mod" + out : out;
}

// Each plain file under `dir` by its normalized name: its size, and its
// SHA-256 when `hashes`. False if it holds anything else (a link, say).
bool listFolder(const std::filesystem::path &dir, bool hashes, std::map<std::string, std::string> &out) {
    std::error_code ec;
    std::map<std::string, std::string> found;
    for (std::filesystem::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const auto status = it->symlink_status(ec);
        if (ec || std::filesystem::is_symlink(status))
            return false;
        if (std::filesystem::is_directory(status))
            continue;
        if (!std::filesystem::is_regular_file(status))
            return false;
        uint64_t size = 0;
        std::string digest;
        if (hashes) {
            if (hashContentFile(it->path(), size, digest))
                return false;
        } else {
            size = it->file_size(ec);
        }
        found[normalizeArchiveName(utf8(it->path().lexically_relative(dir)))] = std::to_string(size) + ":" + digest;
    }
    if (ec)
        return false;
    out = std::move(found);
    return true;
}

// A folder of `store` holding what `staged` does, file for file; empty if none.
std::filesystem::path findSame(const std::filesystem::path &store, const std::filesystem::path &staged) {
    std::map<std::string, std::string> sizes;
    std::map<std::string, std::string> digests;
    if (!listFolder(staged, false, sizes))
        return {};
    std::error_code ec;
    for (std::filesystem::directory_iterator it(store, ec), end; !ec && it != end; it.increment(ec)) {
        // Staging folders start with a dot; links are never followed.
        if (utf8(it->path().filename()).starts_with('.') || !std::filesystem::is_directory(it->symlink_status(ec)))
            continue;
        // Sizes first, so only a likely copy is read whole.
        std::map<std::string, std::string> theirs;
        if (!listFolder(it->path(), false, theirs) || theirs != sizes)
            continue;
        if (digests.empty() && !listFolder(staged, true, digests))
            return {};
        if (listFolder(it->path(), true, theirs) && theirs == digests)
            return it->path();
    }
    return {};
}

} // namespace

Error inspectContentPackage(const std::filesystem::path &package, const ContentPackageLimits &limits,
                            ContentPackageInfo &out) {
    PackageSource zip;
    if (Error e = zip.open(package, limits))
        return e;
    std::vector<PackageFile> files;
    return plan(zip, package, limits, nullptr, out, files);
}

Error importContentPackage(const std::filesystem::path &store, const std::filesystem::path &package,
                           const ContentPackageLimits &limits, std::filesystem::path &folder,
                           const std::map<std::string, std::string> *placement) {
    PackageSource zip;
    if (Error e = zip.open(package, limits))
        return e;
    ContentPackageInfo info;
    std::vector<PackageFile> files;
    if (Error e = plan(zip, package, limits, placement, info, files))
        return e;
    std::error_code ec;
    std::filesystem::create_directories(store, ec);
    if (ec)
        return Error::fail("Can't make " + utf8(store) + ": " + ec.message());
    std::string stageId;
    if (Error e = newContentIdentity(stageId))
        return e;
    const auto stage = store / (".rms-stage-" + stageId);
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            if (!path.empty())
                std::filesystem::remove_all(path, ignored);
        }
    } cleanup{stage};
    const std::string base = folderName(info.name);
    const auto mod = stage / base;
    if (!std::filesystem::create_directories(mod, ec) || ec)
        return Error::fail("Can't make " + utf8(mod));
    std::vector<bool> wanted(zip.entries().size());
    std::vector<const PackageFile *> byIndex(zip.entries().size());
    for (const auto &file : files) {
        wanted[file.index] = true;
        byIndex[file.index] = &file;
    }
    Error unpacked = zip.read(wanted, [&](size_t index, std::vector<uint8_t> &bytes) {
        const PackageFile &file = *byIndex[index];
        const auto to = mod / std::filesystem::path(std::u8string(file.name.begin(), file.name.end()));
        std::filesystem::create_directories(to.parent_path(), ec);
        // A name the disk folds onto another (a case it ignores) is refused, never written over.
        if (ec || std::filesystem::exists(std::filesystem::symlink_status(to, ec)))
            return Error::fail("Can't unpack " + file.entry->name + " from " + utf8(package.filename()));
        std::ofstream out(to, std::ios::binary);
        out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!out.flush())
            return Error::fail("Can't write " + utf8(to));
        return Error::success();
    });
    if (unpacked)
        return unpacked;
    if (!info.manifest) {
        std::ofstream manifest(mod / "reluva.mod.ini", std::ios::binary);
        manifest << "[mod]\nschema=1\nname=" << info.name << "\n";
        if (!manifest.flush())
            return Error::fail("Can't write the manifest of " + info.name);
    }
    // As the library will find it: a manifest it can't read (its own, or
    // one naming the package on more than one line) fails here, not later.
    std::vector<ModInfo> discovered;
    if (Error e = discoverMods(stage, discovered))
        return Error::fail(utf8(package.filename()) + ": " + e.message);

    if (auto same = findSame(store, mod); !same.empty()) {
        folder = std::move(same);
        return Error::success();
    }
    auto final = store / base;
    for (int n = 2; std::filesystem::exists(std::filesystem::symlink_status(final, ec)); ++n)
        final = store / (base + "-" + std::to_string(n));
    std::filesystem::rename(mod, final, ec);
    if (ec)
        return Error::fail("Can't put " + info.name + " in place: " + ec.message());
    folder = std::move(final);
    return Error::success();
}

} // namespace reluva
