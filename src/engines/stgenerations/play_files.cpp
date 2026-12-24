// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stgenerations/play_files.h"

#include "common/md5.h"
#include "common/text.h"
#include "common/zip.h"
#include "engines/stgenerations/formats/locations.h"
#include "engines/stgenerations/formats/resources.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace reluva::stgenerations {

namespace {

// The files of one group, digested as they're added.
class Group {
public:
    explicit Group(std::string what) { _files.what = std::move(what); }

    // An unreadable or missing one counts too: the game goes on without some of them.
    void add(const ResourceManager &resources, const ResourceRef &ref) {
        const std::unique_ptr<SeekableReadStream> stream = resources.open(ref);
        const std::vector<uint8_t> data = stream ? stream->readAll() : std::vector<uint8_t>();
        const std::string head = text::toLower(ref.archive + ":" + ref.name) + " " +
                                 (stream ? std::to_string(data.size()) : "unreadable") + "\n";
        _digest.update(head.data(), head.size());
        _digest.update(data.data(), data.size());
        ++_files.count;
    }

    PlayFiles finish() {
        _files.digest = _digest.hexDigest();
        return _files;
    }

private:
    PlayFiles _files;
    Md5 _digest;
};

// An archive's files but for its sounds and their subtitles, in name order.
std::vector<ResourceRef> members(const ResourceManager &resources, const std::string &archive) {
    std::vector<ResourceRef> refs;
    if (const std::shared_ptr<ZipArchive> zip = resources.getArchive(archive))
        for (const ZipArchive::Entry &entry : zip->entries())
            if (!text::hasSuffixIgnoreCase(entry.name, ".wav") && !text::hasSuffixIgnoreCase(entry.name, ".txt"))
                refs.push_back({archive, entry.name});
    std::sort(refs.begin(), refs.end(),
              [](const ResourceRef &a, const ResourceRef &b) { return text::toLower(a.name) < text::toLower(b.name); });
    return refs;
}

} // namespace

std::vector<PlayFiles> playFiles(const std::filesystem::path &dir, const std::filesystem::path &cd1,
                                 const std::filesystem::path &cd2) {
    ResourceManager resources;
    resources.addSearchPaths(dir, cd1, cd2);
    resources.openArchives();
    resources.scan();

    Group story("story");
    for (const ResourceRef &ref : members(resources, "STELLAR.DAT"))
        if (text::hasSuffixIgnoreCase(ref.name, ".ini"))
            story.add(resources, ref);

    Group missions("away missions");
    for (const Location &location : getLocations()) {
        ResourceRef level;
        if (!findLocationLevel(resources, location, level))
            continue;
        missions.add(resources, level);
        // Its scripts, beside it (Generations::startMission).
        missions.add(resources, {level.archive, level.name.substr(0, level.name.find_last_of("/\\") + 1) + "GAME.BIN"});
    }

    Group battles("space combats");
    for (const ResourceRef &ref : members(resources, "COMBAT.DAT"))
        battles.add(resources, ref);

    return {story.finish(), missions.finish(), battles.finish()};
}

const std::vector<PlayRelease> &playReleases() {
    // As `reluva-tool stgenerations play-files` prints them.
    static const std::vector<PlayRelease> kReleases = {
        {"English, 2 CDs",
         {"8fea3ba46038dabb20388eee156d179b", "ef0c5da37510eef3b26ceb0b9bdd722a", "449b3a67d052874a8ea28a67cdc4ab52"}},
    };
    return kReleases;
}

} // namespace reluva::stgenerations
