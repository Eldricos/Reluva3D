// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/scene_music.h"

#include "common/log.h"
#include "common/random.h"
#include "engines/jedi/formats/music.h"

#include <algorithm>
#include <tuple>
#include <utility>

namespace reluva::jedi {

namespace {

constexpr const char *kList = "CUTMUSE.TXT";
constexpr int kPastCues = 20;
constexpr int kSecond = audio::ImuseFade::kRate;

} // namespace

Error SceneMusic::open() {
    std::vector<uint8_t> data;
    if (Error err = _files.read(kList, data))
        return err;
    return parseMusicSequences(data, _sequences);
}

// 0x242fa
void SceneMusic::setSequence(int number) {
    if (_sequence && _sequence->number == number)
        return;
    _player.stop();
    _playing = nullptr;
    _cue = 0;
    _music.clear();
    const auto sequence = std::ranges::find(_sequences, number, &MusicSequence::number);
    _sequence = sequence == _sequences.end() ? nullptr : &*sequence;
    if (!_sequence)
        return;
    for (const MusicSequence::Cue &cue : _sequence->cues) {
        if (_music.contains(cue.music) || !_files.find(cue.music + ".GMD"))
            continue;
        std::vector<uint8_t> data;
        auto music = std::make_shared<audio::MidiTracks>();
        Error err = _files.read(cue.music + ".GMD", data);
        if (!err)
            err = parseMusic(data, *music);
        if (err)
            log::warning("%s.GMD: %s", cue.music.c_str(), err.message.c_str());
        else
            _music.emplace(cue.music, std::move(music));
    }
}

SceneMusic::Music SceneMusic::find(const std::string &name) const {
    const auto music = _music.find(name);
    return music == _music.end() ? nullptr : music->second;
}

void SceneMusic::change(const Music &to) {
    _player.stop();
    _playing = to;
    if (to)
        _player.start(to);
}

// 0x243c8
void SceneMusic::cue(int number) {
    if (!_sequence || number < 0 || number >= kPastCues || number == _cue)
        return;
    const int before = std::exchange(_cue, number);
    if (number == 0) {
        change(nullptr);
        return;
    }
    if (size_t(number) > _sequence->cues.size())
        return;
    const MusicSequence::Cue &cue = _sequence->cues[size_t(number) - 1];
    const Music next = find(cue.music);
    if (before == 0) {
        change(next);
        return;
    }
    // A cue whose own place is one of these signs doesn't name any.
    switch (cue.fromPart) {
    case 'Z':
        change(nullptr);
        return;
    case '?':
        _player.fade(0, (int(random::below(_random, 3)) + 1) * kSecond);
        return;
    case '.':
        _player.fade(0, 2 * kSecond);
        return;
    case '!':
        _player.fade(0, kSecond);
        return;
    case '0':
        return;
    default:
        break;
    }
    if (next != _playing) {
        change(next);
        return;
    }
    if (cue.fromPart == '1' || (cue.from == 0 && cue.to == 0)) {
        // The music goes on by itself, at the next of its jumps kept for this.
        _player.setHook(1);
        return;
    }
    const audio::ImusePlayer::Place place = _player.place();
    if (std::pair(place.track, place.measure) >= std::pair(cue.fromPart - 'A' + 1, cue.from))
        return;
    _player.jump({cue.toPart - 'A' + 1, cue.to, 1, 0}, false);
    _player.setHook(0);
}

} // namespace reluva::jedi
