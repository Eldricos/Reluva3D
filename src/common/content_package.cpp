// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_package.h"

#include "common/content_identity.h"
#include "common/content_names.h"
#include "common/content_read.h"
#include "common/mod_catalog.h"
#include "common/zip.h"

#include <algorithm>
#include <fstream>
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

// A file to unpack: its entry, and its name in the mod's folder ('/' separated).
struct PackageFile {
    const ZipArchive::Entry *entry = nullptr;
    std::string name;
};

std::string slashes(std::string name) {
    std::replace(name.begin(), name.end(), '\\', '/');
    return name;
}

Error plan(const ZipArchive &zip, const std::filesystem::path &package, const ContentPackageLimits &limits,
           ContentPackageInfo &info, std::vector<PackageFile> &files) {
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
    std::set<std::string> names;
    for (const auto &entry : entries) {
        const std::string name = slashes(entry.name);
        if (!validContentName(name) || isContentStageName(name))
            return Error::fail(where + " has a file that can't be unpacked safely: " + entry.name);
        if (std::count(name.begin(), name.end(), '/') > limits.depth)
            return Error::fail(where + ": " + entry.name + " is in too many folders");
        if (entry.size > limits.fileBytes)
            return Error::fail(where + ": " + entry.name + " is too large to unpack");
        if (entry.size > limits.totalBytes - next.bytes)
            return Error::fail(where + " is too large to unpack");
        next.bytes += entry.size;
        names.insert(normalizeArchiveName(name));
        found.push_back({&entry, name});
    }
    // A file can't be where another file's folder is.
    for (const auto &name : names)
        for (auto slash = name.find('/'); slash != std::string::npos; slash = name.find('/', slash + 1))
            if (names.count(name.substr(0, slash)))
                return Error::fail(where + " has " + name.substr(0, slash) + " as both a file and a folder");
    // One folder holding everything is the package's wrapping, not the mod's.
    const std::string first = found.front().name.substr(0, found.front().name.find('/') + 1);
    const bool wrapped = !first.empty() && first.back() == '/' && std::all_of(found.begin(), found.end(), [&](auto &f) {
        return normalizeArchiveName(f.name.substr(0, first.size())) == normalizeArchiveName(first);
    });
    if (wrapped) {
        next.wrapper = first.substr(0, first.size() - 1);
        for (auto &file : found)
            file.name.erase(0, first.size());
    }
    next.files = found.size();
    next.manifest = std::any_of(found.begin(), found.end(), [](auto &f) { return isContentManifestName(f.name); });
    next.name = wrapped ? next.wrapper : utf8(package.stem());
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
    ZipArchive zip;
    if (Error e = zip.open(package))
        return e;
    std::vector<PackageFile> files;
    return plan(zip, package, limits, out, files);
}

Error importContentPackage(const std::filesystem::path &store, const std::filesystem::path &package,
                           const ContentPackageLimits &limits, std::filesystem::path &folder) {
    ZipArchive zip;
    if (Error e = zip.open(package))
        return e;
    ContentPackageInfo info;
    std::vector<PackageFile> files;
    if (Error e = plan(zip, package, limits, info, files))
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
    for (const auto &file : files) {
        const auto to = mod / std::filesystem::path(std::u8string(file.name.begin(), file.name.end()));
        std::filesystem::create_directories(to.parent_path(), ec);
        // A name the disk folds onto another (a case it ignores) is refused, never written over.
        if (ec || std::filesystem::exists(std::filesystem::symlink_status(to, ec)))
            return Error::fail("Can't unpack " + file.entry->name + " from " + utf8(package.filename()));
        std::vector<uint8_t> bytes;
        if (Error e = zip.read(*file.entry, bytes))
            return e;
        std::ofstream out(to, std::ios::binary);
        out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!out.flush())
            return Error::fail("Can't write " + utf8(to));
    }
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
