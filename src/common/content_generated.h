// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_stack.h"
#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace reluva {

/** One layer's say in a container a session rebuilds. */
struct ContentContainerSource {
    /** The layer it comes from ("install", a mod's folder); part of the cache key. */
    std::string origin;
    /** The container as a layer has it whole, or a layer's folder of members. */
    std::shared_ptr<const Archive> members;
    /** Normalized member names left out: per-resource choices of a layer below. */
    std::set<std::string> hidden;
};

/** A member as the writer is given it, in the container's order. */
struct ContentContainerMember {
    std::string name;
    std::vector<uint8_t> bytes;
};

/** Lays the members out as the engine's archive format; fails on what the format can't hold. */
using ContentContainerWriter =
    std::function<Error(const std::vector<ContentContainerMember> &, std::vector<uint8_t> &)>;

/** A physical container for an engine that reads only whole archives (E5). */
struct ContentContainerRequest {
    std::string game;    ///< engine and game, as "nfs/nfs3"
    std::string release; ///< the release the members come from
    std::string format;  ///< the writer, as "viv"
    std::string formatVersion;
    /** Where the game reads it, relative ("GameData/CarModel/Diab/car.viv"). */
    std::string name;
    /** Lowest first; the first holds the container's own order. */
    std::vector<ContentContainerSource> sources;
    /** The most bytes all members may hold together, and the container. */
    uint64_t limit = 0;
};

/**
 * Build `request`'s container and keep it in `cache`, a folder of Reluva's
 * own. Each member is the highest source's that has it and doesn't hide
 * it, spelled as the lowest that has it spells it; the first source's
 * members keep its order, and the others' new ones follow, sorted by
 * normalized name. The container is kept at `<cache>/<key>/<name>`, the
 * key a derived-cache key (contentCacheKey) of the game, release, format
 * and every member's origin, name and bytes, so another configuration
 * never reads it.
 * Nothing trusted holds a kept container's digest, so the container is
 * built every time and a kept copy is used only if it is the same,
 * byte for byte; one that isn't is replaced in one rename.
 * @param folder Set to `<cache>/<key>`, a folder to read over the game's
 *     files, only on success.
 */
Error generateContentContainer(const ContentContainerRequest &request, const ContentContainerWriter &write,
                               const std::filesystem::path &cache, std::filesystem::path &folder);

/**
 * Keep `files` (normalized names, with their bytes; folders between
 * them by '/') as a folder under `cache`, as generateContentContainer
 * keeps a container: at `<cache>/<key>`, the key `descriptor`'s with
 * every file's name and bytes added, made every time, a kept file used
 * only if it is the same and anything else in the folder removed.
 * @param folder Set to `<cache>/<key>` only on success.
 */
Error keepContentFiles(ContentCacheDescriptor descriptor, const std::map<std::string, std::vector<uint8_t>> &files,
                       const std::filesystem::path &cache, std::filesystem::path &folder);

} // namespace reluva
