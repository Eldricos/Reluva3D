// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/scoobydoo/host/speech.h"

#include "engines/scoobydoo/host/player.h"
#include "engines/scoobydoo/translation.h"
#include "graphics/subtitle_overlay.h"

#include <map>
#include <utility>

namespace reluva::scoobydoo {

std::shared_ptr<SubtitleTrack> startSpeech(System &sys, const GameTarget &target,
                                           const std::vector<ContentFolderLayer> &layers, Player &player,
                                           std::vector<std::string> *log) {
    const auto pack = target.settings.find("translation-pack");
    if (!target.content && pack == target.settings.end())
        return nullptr;
    std::unique_ptr<Archive> files;
    std::vector<SpokenSound> sounds;
    if (Error e = speechFiles(target.path, layers, files); e || (e = spokenSounds(*files, sounds))) {
        if (log)
            log->push_back("Subtitles: " + e.message);
        return nullptr;
    }
    const SubtitleStart start{.game = translationAdapter()->subtitles(*files),
                              .clock = [&player] { return uint64_t(player.milliseconds()); }};
    std::shared_ptr<SubtitleTrack> track;
    if (target.content) {
        track = startSubtitles(sys, *target.content, log, start);
    } else {
        const auto choice = target.settings.find("subtitles");
        track = startSubtitles(sys, pack->second, choice == target.settings.end() ? "" : choice->second, log, start);
    }
    if (!track)
        return nullptr;
    std::map<uint32_t, SpokenSound> byEntry;
    for (SpokenSound &s : sounds)
        byEntry[uint32_t(s.file) << 16 | s.index] = std::move(s);
    player.setOnSound([track, byEntry = std::move(byEntry)](uint16_t file, uint16_t index, uint32_t ms) {
        const auto found = byEntry.find(uint32_t(file) << 16 | index);
        if (found != byEntry.end())
            track->started(found->second.sound, ms, found->second.length);
    });
    return track;
}

} // namespace reluva::scoobydoo
