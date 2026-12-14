// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_generated.h"

#include "common/content_identity.h"
#include "common/content_names.h"
#include "common/content_path_checks.h"
#include "common/content_read.h"
#include "common/content_stack.h"
#include "common/sha256.h"

#include <fstream>
#include <map>
#include <set>
#include <utility>

namespace reluva {

namespace {

void hashText(Sha256 &hash, std::string_view text) {
    const uint64_t size = text.size();
    hash.update(&size, sizeof size);
    hash.update(text.data(), text.size());
}

// Write `bytes` beside `file` and rename them into its place.
Error keep(const std::filesystem::path &file, const std::vector<uint8_t> &bytes) {
    const auto at = contentLongPath(file);
    std::error_code ec;
    std::filesystem::create_directories(at.parent_path(), ec);
    std::string id;
    if (Error e = newContentIdentity(id))
        return e;
    const auto stage = at.parent_path() / (".rms-stage-" + id);
    {
        std::ofstream out(stage, std::ios::binary);
        out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        out.close();
        if (!out) {
            std::filesystem::remove(stage, ec);
            return Error::fail("Can't write " + file.generic_string());
        }
    }
    // A folder in the way is the cache's own damage: it goes. A link is
    // replaced by the rename itself.
    if (std::filesystem::is_directory(std::filesystem::symlink_status(at, ec)))
        std::filesystem::remove_all(at, ec);
    std::filesystem::rename(stage, at, ec);
    if (ec) {
        std::filesystem::remove(stage, ec);
        return Error::fail("Can't keep " + file.generic_string());
    }
    return Error::success();
}

} // namespace

Error generateContentContainer(const ContentContainerRequest &request, const ContentContainerWriter &write,
                               const std::filesystem::path &cache, std::filesystem::path &folder) {
    if (!validContentName(request.name) || request.name.find('\\') != std::string::npos || !write || cache.empty())
        return Error::fail("Invalid container request for " + request.name);

    // Normalized name -> the source it is read from, and its spelling.
    struct Member {
        size_t source = 0;
        std::string spelling;
        std::string read;
    };
    std::map<std::string, Member> members;
    std::vector<std::string> order;
    std::set<std::string> ordered;
    for (size_t i = 0; i < request.sources.size(); ++i) {
        const ContentContainerSource &source = request.sources[i];
        if (!source.members || source.origin.empty())
            return Error::fail("Invalid container source for " + request.name);
        for (const std::string &name : source.members->list()) {
            const std::string key = normalizeArchiveName(name);
            if (source.hidden.count(key))
                continue;
            auto [it, added] = members.try_emplace(key, Member{i, name, name});
            if (!added)
                it->second = {i, it->second.spelling, name};
            if (i == 0 && ordered.insert(key).second)
                order.push_back(key);
        }
    }
    if (members.empty())
        return Error::fail(request.name + " would hold nothing");
    for (const auto &[key, member] : members)
        if (!ordered.count(key))
            order.push_back(key);

    ContentCacheDescriptor descriptor{request.game,          request.release, "1",          request.format,
                                      request.formatVersion, "container",     request.name, {}};
    std::vector<ContentContainerMember> contents;
    uint64_t total = 0;
    for (const std::string &key : order) {
        const Member &member = members.at(key);
        const ContentContainerSource &source = request.sources[member.source];
        ContentContainerMember content{member.spelling, {}};
        if (Error e = source.members->read(member.read, content.bytes))
            return Error::fail(request.name + ": " + e.message);
        total += content.bytes.size();
        if (total > request.limit)
            return Error::fail(request.name + " would be larger than " + std::to_string(request.limit) + " bytes");
        Sha256 hash;
        hashText(hash, "reluva-generated-member-1");
        hashText(hash, source.origin);
        hashText(hash, content.name);
        hash.update(content.bytes.data(), content.bytes.size());
        descriptor.dependencies.push_back({"member", hash.hexDigest()});
        contents.push_back(std::move(content));
    }
    std::string key;
    if (Error e = contentCacheKey(descriptor, key))
        return e;

    std::vector<uint8_t> bytes;
    if (Error e = write(contents, bytes))
        return Error::fail(request.name + ": " + e.message);
    if (bytes.size() > request.limit)
        return Error::fail(request.name + " would be larger than " + std::to_string(request.limit) + " bytes");

    const auto file = cache / key / std::filesystem::path(std::u8string(request.name.begin(), request.name.end()));
    std::vector<uint8_t> kept;
    if (readContentFile(file, request.limit, kept) || kept != bytes)
        if (Error e = keep(file, bytes))
            return e;
    folder = cache / key;
    return Error::success();
}

Error keepContentFiles(ContentCacheDescriptor descriptor, const std::map<std::string, std::vector<uint8_t>> &files,
                       const std::filesystem::path &cache, std::filesystem::path &folder) {
    if (cache.empty())
        return Error::fail("No cache to keep files in");
    for (const auto &[name, bytes] : files) {
        if (!validContentName(name) || name.find('\\') != std::string::npos || name.ends_with('/'))
            return Error::fail("Not a file's name: " + name);
        Sha256 hash;
        hashText(hash, "reluva-kept-file-1");
        hashText(hash, name);
        hash.update(bytes.data(), bytes.size());
        descriptor.dependencies.push_back({"file", hash.hexDigest()});
    }
    std::string key;
    if (Error e = contentCacheKey(descriptor, key))
        return e;
    const auto root = cache / key;
    auto path = [&root](const std::string &name) {
        return root / std::filesystem::path(std::u8string(name.begin(), name.end()));
    };
    // What else is there is damage: it goes first, so nothing is in a file's way.
    const auto longRoot = contentLongPath(root);
    std::set<std::filesystem::path> wanted;
    for (const auto &[name, bytes] : files)
        for (auto at = contentLongPath(path(name)); at != longRoot && at.has_relative_path(); at = at.parent_path())
            wanted.insert(at);
    std::error_code ec;
    std::vector<std::filesystem::path> extra;
    for (auto it = std::filesystem::recursive_directory_iterator(longRoot, ec);
         !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
        if (!wanted.count(it->path())) {
            extra.push_back(it->path());
            it.disable_recursion_pending();
        }
    for (const auto &unwanted : extra)
        std::filesystem::remove_all(unwanted, ec);
    for (const auto &[name, bytes] : files) {
        const auto file = path(name);
        std::vector<uint8_t> kept;
        if (readContentFile(file, bytes.size(), kept) || kept != bytes)
            if (Error e = keep(file, bytes))
                return e;
    }
    std::filesystem::create_directories(longRoot, ec);
    folder = root;
    return Error::success();
}

} // namespace reluva
