// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/audio/speaker.h"

#include "engines/paganitzu/game/sounds.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace reluva::paganitzu {

namespace {

constexpr int kPart = 1;
constexpr size_t kMostWaiting = 38; // notes, besides the one playing

} // namespace

void Speaker::playThrough(audio::Mixer &mixer) {
    _queue = std::make_shared<audio::SoundQueue>();
    mixer.playOutput(_queue, audio::SoundType::kEffects);
}

uint64_t Speaker::play(SoundEffect effect, uint64_t now) {
    if (!_on)
        return now;
    const Notes made = makeNotes(kPart, int(effect));
    _inBackground = _inBackground || made.isTune;
    for (const audio::SpeakerNote &note : made.notes) {
        if (!_inBackground && !_ends.empty())
            now = std::max(now, _ends.back());
        while (!_ends.empty() && _ends.front() <= now)
            _ends.pop_front();
        if (_ends.size() > kMostWaiting) {
            now = _ends.front();
            _ends.pop_front();
        }
        _ends.push_back((_ends.empty() ? now : _ends.back()) + uint64_t(note.clocks));
    }
    if (_queue) {
        std::shared_ptr<const audio::Sound> &sound = _sounds[effect];
        if (!sound)
            sound = std::make_shared<const audio::Sound>(audio::renderSpeaker(made.notes));
        _queue->push(sound, int(effect));
    }
    return now;
}

} // namespace reluva::paganitzu
