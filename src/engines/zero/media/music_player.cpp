// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/media/music_player.h"

#include <algorithm>

namespace reluva::zero {

bool MusicPlayer::start(const std::string &name) {
    const SoundSettings::Music *music = _sounds.settings().music(hashName(name));
    if (!music)
        return false;
    for (Entry &entry : _entries)
        if (entry.name == hashName(name)) {
            entry.wanted = true;
            return true;
        }
    Entry entry;
    entry.name = hashName(name);
    entry.music = music;
    entry.rested = music->shortestPause; // it may start at once
    _entries.push_back(entry);
    return true;
}

void MusicPlayer::stop(const std::string &name) {
    for (Entry &entry : _entries)
        if (entry.name == hashName(name))
            entry.wanted = false;
}

bool MusicPlayer::isPlaying(const std::string &name) const {
    return std::any_of(_entries.begin(), _entries.end(), [this, hashed = hashName(name)](const Entry &entry) {
        return entry.name == hashed && entry.playing != kNotPlayed && _sounds.isPlaying(entry.playing);
    });
}

void MusicPlayer::leave(Entry &entry) {
    if (entry.leaving >= 0)
        return;
    entry.leaving = entry.music->fadeOut;
    _sounds.fade(entry.playing, 1, 0, entry.music->fadeOut);
}

// By 0x56d6c0.
void MusicPlayer::update(float seconds) {
    for (Entry &entry : _entries) {
        if (entry.playing == kNotPlayed) {
            entry.rested += seconds;
            continue;
        }
        entry.played += seconds;
        if (entry.leaving >= 0 && (entry.leaving -= seconds) <= 0)
            _sounds.stop(entry.playing);
        if (!_sounds.isPlaying(entry.playing)) {
            entry.playing = kNotPlayed;
            entry.leaving = -1;
            entry.rested = 0;
        }
    }
    std::erase_if(_entries, [](const Entry &entry) { return !entry.wanted && entry.playing == kNotPlayed; });

    Entry *best = nullptr;
    for (Entry &entry : _entries)
        if (entry.wanted && (entry.playing != kNotPlayed || entry.rested >= entry.music->shortestPause) &&
            (!best || entry.music->priority > best->music->priority))
            best = &entry;
    const auto now =
        std::find_if(_entries.begin(), _entries.end(), [](const Entry &entry) { return entry.playing != kNotPlayed; });
    if (now != _entries.end()) {
        if (!now->wanted || (&*now != best && now->played >= now->music->shortestPlay))
            leave(*now);
        return;
    }
    if (!best)
        return;
    best->playing = _sounds.play(best->music->sound);
    best->played = 0;
    best->rested = 0; // a stream that can't be played is tried again after its rest
    if (best->playing != kNotPlayed)
        _sounds.fade(best->playing, 0, 1, best->music->fadeIn);
}

} // namespace reluva::zero
