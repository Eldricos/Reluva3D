// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stharbinger/play_files.h"

#include "common/detection.h"
#include "common/fs.h"
#include "common/md5.h"
#include "common/stream.h"
#include "engines/stharbinger/formats/resources.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string_view>

namespace reluva::stharbinger {

namespace {

enum Group { kScripts, kActionSequences, kAnimations, kConversations, kGroupCount };

struct Rule {
    Group group;
    std::string_view folder;
    std::string_view extension;
    bool whole; // else its size and first kDetectionHashBytes, which have its length in frames
};

constexpr Rule kRules[] = {
    // Each target's strength is in its sprite. A sequence is as long as its
    // video, and is passed over if there is none (Arcade::start).
    {kActionSequences, "SPRITES/", ".RLE", true},
    {kActionSequences, "TORPEDOS/", ".RLE", true},
    {kActionSequences, "SOUND/", ".MUS", true},
    {kActionSequences, "MOVIES/", ".SMK", false},
    // Scripts wait for an animation to end.
    {kAnimations, "ANIMS/", ".RLE", false},
    // A conversation without its speech is passed over (Resources::openSpeech).
    {kConversations, "DIALOGUE/", ".ALL", false},
    {kConversations, "DIALOGUE/", ".LST", false},
    {kConversations, "PHONEMES/", ".ALL", false},
    {kConversations, "PHONEMES/", ".LST", false},
};

// What Resources reads of the program's own files: the scenes, their lists
// and cross-references, the conversations, and the linker's tables.
constexpr std::string_view kScriptArchives[] = {"CC", "CCS", "CA",  "CB",  "CS",  "CD", "CT",
                                                "CH", "CV",  "CCB", "CCQ", "CCF", "CCR"};

constexpr Rule kScriptRule = {kScripts, "", "", true};

bool isScript(std::string_view name) {
    if (name == "DS9.LCC" || name == "DS9.LVM" || name == "DS9.LDM")
        return true;
    return std::any_of(std::begin(kScriptArchives), std::end(kScriptArchives), [&](std::string_view archive) {
        return name.starts_with(archive) &&
               (name.substr(archive.size()) == ".ALL" || name.substr(archive.size()) == ".LST");
    });
}

const Rule *ruleFor(std::string_view name) {
    if (isScript(name))
        return &kScriptRule;
    for (const Rule &rule : kRules)
        if (name.starts_with(rule.folder) && name.ends_with(rule.extension))
            return &rule;
    return nullptr;
}

} // namespace

std::vector<PlayFiles> playFiles(const std::vector<GamePart> &parts) {
    Resources resources;
    for (const GamePart &part : parts)
        resources.addGamePath(part.folder.string());
    std::vector<std::string> names;
    for (const std::string &name : resources.getSearchSet().list())
        names.push_back(fs::normalizeDosPath(name));
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());

    std::vector<PlayFiles> files(kGroupCount);
    files[kScripts].what = "scripts";
    files[kActionSequences].what = "action sequences";
    files[kAnimations].what = "animations";
    files[kConversations].what = "conversations";
    Md5 digests[kGroupCount];
    std::vector<uint8_t> data;
    for (const std::string &name : names) {
        const Rule *rule = ruleFor(name);
        if (!rule)
            continue;
        const auto stream = resources.openFile(name);
        const int64_t size = stream ? stream->size() : -1;
        const std::string head = name + " " + std::to_string(size) + "\n";
        digests[rule->group].update(head.data(), head.size());
        ++files[rule->group].count;
        if (!stream)
            continue;
        data.resize(size_t(rule->whole ? size : std::min(size, int64_t(kDetectionHashBytes))));
        data.resize(stream->read(data.data(), uint32_t(data.size())));
        digests[rule->group].update(data.data(), data.size());
    }
    for (int group = 0; group < kGroupCount; ++group)
        files[size_t(group)].digest = digests[group].hexDigest();
    return files;
}

const std::vector<PlayRelease> &playReleases() {
    // As `reluva-tool stharbinger play-files` prints them.
    static const std::vector<PlayRelease> kReleases = {
        {"English (DOS)",
         {"5a2a8bdd5640edc2b79ff78111d0ae54", "ea72007e8cef14ac171ae5983077191d", "a6dc32c4f5c4dbb91d9c90e326d13e63",
          "70e7d5524f3c1ba9538f402aa86cfa14"}},
    };
    return kReleases;
}

namespace {

size_t differences(const std::vector<PlayFiles> &files, const PlayRelease &release) {
    size_t count = 0;
    for (size_t i = 0; i < files.size(); ++i)
        count += i >= release.digests.size() || files[i].digest != release.digests[i];
    return count;
}

} // namespace

const PlayRelease *playRelease(const std::vector<PlayFiles> &files, const std::vector<PlayRelease> &releases) {
    for (const PlayRelease &release : releases)
        if (differences(files, release) == 0)
            return &release;
    return nullptr;
}

std::vector<std::string> alteredPlayFiles(const std::vector<PlayFiles> &files,
                                          const std::vector<PlayRelease> &releases) {
    const auto closest =
        std::min_element(releases.begin(), releases.end(), [&](const PlayRelease &a, const PlayRelease &b) {
            return differences(files, a) < differences(files, b);
        });
    std::vector<std::string> altered;
    for (size_t i = 0; i < files.size(); ++i)
        if (closest == releases.end() || i >= closest->digests.size() || files[i].digest != closest->digests[i])
            altered.push_back("The files of its " + files[i].what + " aren't a known release's.");
    return altered;
}

} // namespace reluva::stharbinger
