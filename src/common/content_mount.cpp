// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_mount.h"

#include "common/mod_directory_archive.h"

namespace reluva {

namespace {

Error mountFolder(ContentStack &stack, const std::string &id, ContentKind kind,
                  const std::filesystem::path &folder, const std::unordered_set<std::string> &deletions) {
    auto archive = std::make_unique<ModDirectoryArchive>();
    if (Error e = archive->open(folder))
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

} // namespace

Error mountLooseContent(const ContentLaunchPlan &plan, std::unique_ptr<Archive> base, ContentStack &out) {
    ContentStack stack;
    if (Error e = stack.add({"base", ContentKind::kBase, std::move(base), {}}))
        return e;
    for (const auto &item : plan.officialContent) {
        if (Error e = mountFolder(stack, "official:" + item.id, item.kind, item.folder, item.deletions))
            return e;
    }
    for (const auto &mod : plan.mountedMods) {
        if (mod.kind == ContentKind::kNativeMod)
            return Error::fail("Native mods require an engine-specific mount adapter");
        if (mod.kind != ContentKind::kCommunityOverlay && mod.kind != ContentKind::kCompatibilityPatch)
            return Error::fail("Unsupported loose mod kind: " + mod.id);
        if (Error e = mountFolder(stack, "mod:" + mod.id, mod.kind, mod.folder, {}))
            return e;
    }
    out = std::move(stack);
    return Error::success();
}

Error contentPaths(const std::filesystem::path &dataRoot, std::string_view target,
                   std::string_view profile, std::string_view cacheKey, ContentPaths &out) {
    if (!dataRoot.is_absolute() || !validComponent(target) || !validComponent(profile) ||
        !validComponent(cacheKey))
        return Error::fail("Invalid content storage root or identity");
    const auto root = dataRoot / "content" / encodeComponent(target) / encodeComponent(profile);
    out = {root / "saves", root / "settings", root / "cache" / encodeComponent(cacheKey)};
    return Error::success();
}

} // namespace reluva
