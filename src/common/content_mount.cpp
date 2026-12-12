// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_mount.h"
#include "common/content_storage.h"

#include "common/mod_directory_archive.h"

#include "common/content_path_checks.h"
#include "common/content_names.h"
#include "common/fs.h"

#include <algorithm>
#include <utility>

#if !defined(_WIN32)
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace reluva {

namespace {

Error mountFolder(ContentStack &stack, const std::string &id, ContentKind kind, const std::filesystem::path &folder,
                  const std::unordered_set<std::string> &deletions, uint64_t maxResourceBytes) {
    auto archive = std::make_unique<ModDirectoryArchive>();
    if (Error e = archive->open(folder, maxResourceBytes))
        return Error::fail(id + ": " + e.message);
    return stack.add({id, kind, std::move(archive), deletions});
}

std::string encodeComponent(std::string_view value) {
    constexpr char kHex[] = "0123456789abcdef";
    std::string encoded = "id-";
    for (unsigned char c : value) {
        encoded += kHex[c >> 4];
        encoded += kHex[c & 15];
    }
    return encoded;
}

bool validComponent(std::string_view value) {
    return !value.empty() && value.size() <= 100 && value.find('\0') == std::string_view::npos;
}

Error checkDirectory(const std::filesystem::path &path, bool create) {
    if (!path.is_absolute())
        return Error::fail("Storage path must be absolute");
    for (const auto &part : path.relative_path())
        if (part == "." || part == "..")
            return Error::fail("Storage path contains traversal components");
#if !defined(_WIN32)
    // Hold each parent descriptor while opening or creating its child.
    struct Directory {
        int fd;
        ~Directory() {
            if (fd >= 0)
                ::close(fd);
        }
    } directory{::open(path.root_path().c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW)};
    if (directory.fd < 0)
        return Error::fail("Cannot open storage filesystem root");
    for (const auto &part : path.relative_path()) {
        if (part.empty())
            continue;
        int next = ::openat(directory.fd, part.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
        if (next < 0 && errno == ENOENT) {
            if (!create)
                return Error::success();
            if (::mkdirat(directory.fd, part.c_str(), 0700) != 0 && errno != EEXIST)
                return Error::fail("Cannot create storage directory: " + part.string());
            next = ::openat(directory.fd, part.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
        }
        if (next < 0)
            return Error::fail("Unsafe storage directory: " + part.string());
        ::close(directory.fd);
        directory.fd = next;
    }
#else
    std::error_code ec;
    std::filesystem::path current = path.root_path();
    for (const auto &part : path.relative_path()) {
        current /= part;
        const std::filesystem::path native(contentWindowsPath(current));
        auto status = std::filesystem::symlink_status(native, ec);
        if (ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(status))) {
            if (!create)
                return Error::success();
            ec.clear();
            std::filesystem::create_directory(native, ec);
            if (ec)
                return Error::fail("Cannot create " + current.string() + ": " + ec.message());
            status = std::filesystem::symlink_status(native, ec);
        }
        if (ec || !std::filesystem::is_directory(status) || !plainContentEntry(current, status))
            return Error::fail("Unsafe storage directory: " + current.string());
    }
#endif
    return Error::success();
}

} // namespace

Error mountLooseContent(const ContentLaunchPlan &plan, std::unique_ptr<Archive> base, ContentStack &out) {
    return mountLooseContent(plan, std::move(base), 256ull * 1024 * 1024, out);
}

Error mountLooseContent(const ContentLaunchPlan &plan, std::unique_ptr<Archive> base, uint64_t maxResourceBytes,
                        ContentStack &out) {
    if (!plan.valid())
        return Error::fail("Content plan has not been resolved");
    ContentStack stack;
    if (Error e = stack.add({"base", ContentKind::kBase, std::move(base), {}}))
        return e;
    for (const auto &item : plan.officialContent()) {
        // A ContentStack layer hides names; it can't move one.
        if (!item.renames.empty())
            return Error::fail("official:" + item.id + " renames files, which loose content can't");
        if (Error e =
                mountFolder(stack, "official:" + item.id, item.kind, item.folder, item.deletions, maxResourceBytes))
            return e;
    }
    for (const auto &mod : plan.mountedMods()) {
        if (mod.kind == ContentKind::kNativeMod)
            return Error::fail("Native mods require an engine-specific mount adapter");
        if (mod.kind != ContentKind::kCommunityOverlay && mod.kind != ContentKind::kCompatibilityPatch)
            return Error::fail("Unsupported loose mod kind: " + mod.id);
        if (Error e = mountFolder(stack, "mod:" + mod.id, mod.kind, mod.folder, {}, maxResourceBytes))
            return e;
    }
    out = std::move(stack);
    return Error::success();
}

std::vector<std::string> ContentContainers::list() const {
    std::vector<std::string> names;
    names.reserve(_containers.size());
    for (const auto &[name, stack] : _containers)
        names.push_back(name);
    return names;
}

const ContentStack *ContentContainers::find(std::string_view container) const {
    if (!validContentName(container))
        return nullptr;
    const auto it = _containers.find(normalizeArchiveName(container));
    return it == _containers.end() ? nullptr : &it->second;
}

Error mountContentContainers(const ContentLaunchPlan &plan, std::vector<ContainerContribution> contributions,
                             ContentContainers &out) {
    if (!plan.valid())
        return Error::fail("Content plan has not been resolved");
    std::map<std::string, std::pair<size_t, ContentKind>> origins;
    origins.emplace("base", std::make_pair(0, ContentKind::kBase));
    for (const auto &item : plan.officialContent())
        origins.emplace("official:" + item.id, std::make_pair(origins.size(), item.kind));
    for (const auto &mod : plan.mountedMods())
        origins.emplace("mod:" + mod.id, std::make_pair(origins.size(), mod.kind));
    for (auto &entry : contributions) {
        if (!validContentName(entry.container) || isContentManagementName(normalizeArchiveName(entry.container)))
            return Error::fail("Invalid logical container: " + entry.container);
        if (!origins.count(entry.origin))
            return Error::fail("Unauthorized container origin: " + entry.origin);
        if (entry.origin == "base" && !entry.deletions.empty())
            return Error::fail("Base container cannot declare whiteouts");
        entry.container = normalizeArchiveName(entry.container);
    }
    std::stable_sort(contributions.begin(), contributions.end(), [&](const auto &a, const auto &b) {
        return origins.at(a.origin).first < origins.at(b.origin).first;
    });
    ContentContainers next;
    for (auto &entry : contributions) {
        const auto kind = origins.at(entry.origin).second;
        if (Error e = next._containers[entry.container].add(
                {entry.origin, kind, std::move(entry.archive), std::move(entry.deletions)}))
            return Error::fail(entry.container + ": " + e.message);
    }
    out = std::move(next);
    return Error::success();
}

Error contentPaths(const std::filesystem::path &dataRoot, std::string_view target, std::string_view profile,
                   std::string_view cacheKey, ContentPaths &out) {
    if (!dataRoot.is_absolute() || !validComponent(target) || !validComponent(profile) || !validComponent(cacheKey))
        return Error::fail("Invalid content storage root or identity");
    const auto root = dataRoot / "content" / encodeComponent(target) / encodeComponent(profile);
    out = {root / "saves", root / "settings", root / "cache" / encodeComponent(cacheKey)};
    return Error::success();
}

Error contentPathsForSave(const std::filesystem::path &dataRoot, std::string_view target, std::string_view profile,
                          std::string_view saveNamespace, std::string_view cacheKey, ContentPaths &out) {
    if (!validComponent(saveNamespace))
        return Error::fail("Invalid save compatibility namespace");
    ContentPaths paths;
    if (Error e = contentPaths(dataRoot, target, profile, cacheKey, paths))
        return e;
    paths.saves /= encodeComponent(saveNamespace);
    out = std::move(paths);
    return Error::success();
}

namespace {

Error checkedManagementRoot(const std::filesystem::path &dataRoot,
                            const std::vector<std::filesystem::path> &protectedRoots, std::filesystem::path &out) {
    if (!dataRoot.is_absolute() || protectedRoots.empty())
        return Error::fail("Dedicated data root and protected roots are required");
    std::error_code ec;
    if (Error e = checkDirectory(dataRoot, false))
        return e;
    auto root = std::filesystem::canonical(dataRoot, ec);
    if (ec || !std::filesystem::is_directory(root, ec) || ec)
        return Error::fail("Data root must be an existing directory");
    if (root == root.root_path())
        return Error::fail("Data root must not be a filesystem root");
    std::vector<ProtectedContentRoot> sources;
    for (const auto &protectedRoot : protectedRoots)
        sources.push_back({protectedRoot, ProtectedContentKind::kExternalLibrary});
    if (Error e = validateContentWriteBoundary(root, sources))
        return e;
    out = std::move(root);
    return Error::success();
}

Error preparePaths(const std::filesystem::path &dataRoot, std::string_view target, std::string_view profile,
                   std::string_view saveNamespace, std::string_view cacheKey,
                   const std::vector<std::filesystem::path> &protectedRoots, ContentPaths &out) {
    std::filesystem::path root;
    if (Error e = checkedManagementRoot(dataRoot, protectedRoots, root))
        return e;
    ContentPaths paths;
    if (Error e = contentPaths(root, target, profile, cacheKey, paths))
        return e;
    if (!saveNamespace.empty()) {
        if (!validComponent(saveNamespace))
            return Error::fail("Invalid save compatibility namespace");
        paths.saves /= encodeComponent(saveNamespace);
    }
    for (const auto &path : {paths.saves, paths.settings, paths.cache})
        if (Error e = checkDirectory(path, false))
            return e;
    for (const auto &path : {paths.saves, paths.settings, paths.cache})
        if (Error e = checkDirectory(path, true))
            return e;
    out = std::move(paths);
    return Error::success();
}

} // namespace

Error prepareProfileDirectory(const std::filesystem::path &root, std::string_view targetId,
                              const std::vector<std::filesystem::path> &protectedRoots, std::filesystem::path &out) {
    if (!validLocalContentId(targetId))
        return Error::fail("Invalid target identity");
    std::filesystem::path checked;
    if (Error e = checkedManagementRoot(root, protectedRoots, checked))
        return e;
    auto directory = checked / ("target-" + std::string(targetId));
    if (Error e = checkDirectory(directory, false))
        return e;
    if (Error e = checkDirectory(directory, true))
        return e;
    out = std::move(directory);
    return Error::success();
}

Error prepareContentPaths(const std::filesystem::path &dataRoot, std::string_view target, std::string_view profile,
                          std::string_view cacheKey, const std::vector<std::filesystem::path> &protectedRoots,
                          ContentPaths &out) {
    return preparePaths(dataRoot, target, profile, {}, cacheKey, protectedRoots, out);
}

Error prepareContentPathsForSave(const std::filesystem::path &dataRoot, std::string_view target,
                                 std::string_view profile, std::string_view saveNamespace, std::string_view cacheKey,
                                 const std::vector<std::filesystem::path> &protectedRoots, ContentPaths &out) {
    if (!validComponent(saveNamespace))
        return Error::fail("Invalid save compatibility namespace");
    return preparePaths(dataRoot, target, profile, saveNamespace, cacheKey, protectedRoots, out);
}

Error prepareRegisteredProfileDirectory(const std::filesystem::path &root, std::string_view targetId,
                                        const LocalModRegistry &registry,
                                        const std::vector<std::filesystem::path> &protectedRoots,
                                        std::filesystem::path &out) {
    auto roots = protectedRoots;
    if (Error e = collectRegisteredProtectedRoots(registry, roots))
        return e;
    return prepareProfileDirectory(root, targetId, roots, out);
}

Error prepareRegisteredContentPaths(const std::filesystem::path &dataRoot, std::string_view target,
                                    std::string_view profile, std::string_view saveNamespace, std::string_view cacheKey,
                                    const LocalModRegistry &registry,
                                    const std::vector<std::filesystem::path> &protectedRoots, ContentPaths &out) {
    auto roots = protectedRoots;
    if (Error e = collectRegisteredProtectedRoots(registry, roots))
        return e;
    if (saveNamespace.empty())
        return prepareContentPaths(dataRoot, target, profile, cacheKey, roots, out);
    return prepareContentPathsForSave(dataRoot, target, profile, saveNamespace, cacheKey, roots, out);
}

} // namespace reluva
