// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_fingerprint.h"
#include "common/log.h"
#include "engines/engine.h"

#include <functional>
#include <map>
#include <string>

namespace reluva {

/** The key of each engine's *Network play: only players with the same files*. */
inline constexpr const char *kSameFilesOption = "same_files";

/**
 * What a game's network play compares with other players' (P6.3), from
 * its target, as each engine's run hands it to its network code (P8.4b).
 */
struct ContentNetwork {
    /** The digest of what the game plays; empty, and logged, if it can't be worked out. Any thread may call it. */
    std::function<std::string()> fingerprint;
    /** Players with other files are turned away, not only told. */
    bool sameFilesOnly = false;
};

/**
 * Whether `option` is on in `settings`, as the launcher shows it: a
 * checkbox unless "0" (unset, its default); a list at "on" (unset, its
 * first choice).
 */
inline bool optionOn(const std::map<std::string, std::string> &settings, const GameOption &option) {
    const auto it = settings.find(option.key);
    if (option.choices.empty())
        return it == settings.end() ? option.defaultOn : it->second != "0";
    return (it == settings.end() ? option.choices.front().first : it->second) == "on";
}

/**
 * The digest of what `target` plays: its profile's layers, mods, choices
 * and approved code, or without one its official layers; empty, and
 * logged, if it can't be worked out.
 */
inline std::string targetFingerprint(const GameTarget &target) {
    ContentFingerprint print;
    const Error err = target.content
                          ? fingerprintContentSession(*target.content, print)
                          : fingerprintGameContent(target.engineId, target.gameId, target.official, {}, print);
    if (err) {
        log::warning("The game's files can't be compared in network play: %s", err.message.c_str());
        return {};
    }
    return print.digest;
}

/**
 * `target`'s network play, `sameFiles` its engine's option as the
 * engine's options or engineOptions declare it.
 */
inline ContentNetwork contentNetwork(const GameTarget &target, const GameOption &sameFiles) {
    // Its own copy: the network code may ask on its thread after the run's target is gone.
    return {[target] { return targetFingerprint(target); }, optionOn(target.settings, sameFiles)};
}

} // namespace reluva
