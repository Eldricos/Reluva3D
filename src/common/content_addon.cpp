// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_addon.h"

#include "common/content_identity.h"
#include "common/content_names.h"
#include "common/content_read.h"
#include "common/fs.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <set>

namespace reluva {

namespace {

struct FileId {
    uint64_t size = 0;
    std::string sha256;
    bool operator==(const FileId &) const = default;
};

std::string fileName(const std::filesystem::path &path) {
    const auto name = path.filename().u8string();
    return {name.begin(), name.end()};
}

// Each file by its name; fails on a name the mod's folder can't hold.
Error identify(const ContentAddOn &addOn, std::map<std::string, FileId> &out) {
    // A one-line name, as its manifest holds it.
    if (addOn.name.empty() || std::any_of(addOn.name.begin(), addOn.name.end(),
                                          [](char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7f; }))
        return Error::fail("An add-on needs a one-line name");
    if (addOn.files.empty())
        return Error::fail("Add-on " + addOn.name + " has no files");
    std::map<std::string, FileId> files;
    std::set<std::string> folded;
    for (const auto &path : addOn.files) {
        const std::string name = fileName(path);
        if (!validContentName(name) || name.find('/') != std::string::npos ||
            isContentManagementName(normalizeArchiveName(name)) || !folded.insert(fs::toLower(name)).second)
            return Error::fail("Add-on " + addOn.name + " can't hold a file named " + name);
        FileId id;
        if (Error e = hashContentFile(path, id.size, id.sha256))
            return Error::fail("Add-on " + addOn.name + ": " + e.message);
        files.emplace(name, std::move(id));
    }
    out = std::move(files);
    return Error::success();
}

// Whether `dir` holds exactly `files` beside its manifest.
bool holds(const std::filesystem::path &dir, const std::map<std::string, FileId> &files) {
    std::error_code ec;
    size_t found = 0;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = fileName(it->path());
        if (isContentManifestName(name))
            continue;
        const auto wanted = files.find(name);
        if (wanted == files.end() || !std::filesystem::is_regular_file(it->symlink_status(ec)))
            return false;
        FileId id;
        if (hashContentFile(it->path(), id.size, id.sha256) || id != wanted->second)
            return false;
        ++found;
    }
    return !ec && found == files.size();
}

std::filesystem::path findIn(const std::filesystem::path &store, const std::map<std::string, FileId> &files) {
    std::error_code ec;
    for (std::filesystem::directory_iterator it(store, ec), end; !ec && it != end; it.increment(ec))
        // Staging folders start with a dot; links are never followed.
        if (!fileName(it->path()).starts_with('.') && std::filesystem::is_directory(it->symlink_status(ec)) &&
            holds(it->path(), files))
            return it->path();
    return {};
}

// A folder name from the add-on's: lower case, letters, digits, '.', '-' and '_'.
std::string folderName(std::string_view name) {
    std::string out;
    for (const char c : name) {
        const char lower = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
        const bool plain = (lower >= 'a' && lower <= 'z') || (lower >= '0' && lower <= '9') || lower == '-' ||
                           lower == '_' || (lower == '.' && !out.empty());
        out += plain ? lower : '-';
    }
    return out.empty() || out.front() == '-' ? "add-on" + out : out;
}

} // namespace

std::filesystem::path findContentAddOn(const std::filesystem::path &store, const ContentAddOn &addOn) {
    std::map<std::string, FileId> files;
    if (identify(addOn, files))
        return {};
    return findIn(store, files);
}

Error takeContentAddOn(const std::filesystem::path &store, const ContentAddOn &addOn, std::filesystem::path &folder) {
    std::map<std::string, FileId> files;
    if (Error e = identify(addOn, files))
        return e;
    if (auto existing = findIn(store, files); !existing.empty()) {
        folder = std::move(existing);
        return Error::success();
    }
    std::error_code ec;
    std::filesystem::create_directories(store, ec);
    if (ec)
        return Error::fail("Can't make " + store.string() + ": " + ec.message());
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
    if (!std::filesystem::create_directory(stage, ec) || ec)
        return Error::fail("Can't make " + stage.string());
    for (const auto &path : addOn.files) {
        const std::string name = fileName(path);
        const auto to = stage / path.filename();
        if (!std::filesystem::copy_file(path, to, ec) || ec)
            return Error::fail("Can't copy " + path.string() + ": " + ec.message());
        // The original may have changed since it was identified.
        FileId copied;
        if (Error e = hashContentFile(to, copied.size, copied.sha256))
            return e;
        if (copied != files.at(name))
            return Error::fail(path.string() + " changed while it was copied");
    }
    {
        std::ofstream manifest(stage / "reluva.mod.ini", std::ios::binary);
        manifest << "[mod]\nschema=1\nname=" << addOn.name << "\n";
        if (!manifest.flush())
            return Error::fail("Can't write the manifest of add-on " + addOn.name);
    }
    const std::string base = folderName(addOn.name);
    auto final = store / base;
    for (int n = 2; std::filesystem::exists(std::filesystem::symlink_status(final, ec)); ++n)
        final = store / (base + "-" + std::to_string(n));
    std::filesystem::rename(stage, final, ec);
    if (ec)
        return Error::fail("Can't put add-on " + addOn.name + " in place: " + ec.message());
    cleanup.path.clear();
    folder = std::move(final);
    return Error::success();
}

} // namespace reluva
