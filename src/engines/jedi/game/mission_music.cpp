// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/mission_music.h"

#include "common/log.h"
#include "common/random.h"
#include "engines/jedi/formats/music.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <string_view>
#include <utility>

namespace reluva::jedi {

namespace {

// How long both tunes sound as one takes over: in the last beat of one's
// measure, and the last before the measure where the other is entered.
constexpr int kStepsTogether = 15;
constexpr int kLastBeat = 4;
constexpr int kTickToCross = 300;
constexpr int kTickToEnter = 400;

constexpr const char *kStartNew = "start new";
constexpr const char *kNoPlaces = "clear callback";

const char *wordFor(MissionMood mood) {
    return mood == MissionMood::kFight ? "fight " : "stalk ";
}

MissionMood otherThan(MissionMood mood) {
    return mood == MissionMood::kFight ? MissionMood::kStalk : MissionMood::kFight;
}

} // namespace

void MissionTunes::open(const GameFiles &files, int mission) {
    for (const MissionMood mood : {MissionMood::kStalk, MissionMood::kFight}) {
        char name[16];
        std::snprintf(name, sizeof(name), "%s-%02d.GMD", mood == MissionMood::kFight ? "FIGHT" : "STALK", mission);
        std::vector<uint8_t> data;
        auto music = std::make_shared<audio::MidiTracks>();
        Error err = files.read(name, data);
        if (!err)
            err = parseMusic(data, *music);
        if (err)
            log::warning("%s: %s", name, err.message.c_str());
        else
            set(mood, std::move(music));
    }
}

void MissionTunes::wait(Wait what, const Tune &in) {
    _wait = what;
    _waitsIn = &in;
}

// 0x241c4
void MissionTunes::setMood(audio::ImuseSequencer &sequencer, MissionMood mood) {
    Tune &tune = tuneOf(mood);
    if ((_hasMood && mood == _mood) || !tune.music)
        return;
    if (!_hasMood) {
        _playing = &tune;
        sequencer.start(tune.music);
    } else if (_wait == Wait::kNothing) {
        wait(Wait::kToLeave, tuneOf(_mood));
    }
    _hasMood = true;
    _mood = mood;
}

void MissionTunes::pass(audio::ImuseSequencer &sequencer, const std::string &marker) {
    if (_waitsIn != _playing)
        return;
    switch (_wait) {
    case Wait::kNothing:
        break;
    case Wait::kToLeave:
        leave(sequencer, marker);
        break;
    case Wait::kToCross:
        cross(sequencer, marker);
        break;
    case Wait::kToEnter:
        enter(sequencer, marker);
        break;
    }
}

// 0x248bc. Markers name the track to go over by; "slow" ones are for the end of a fight.
void MissionTunes::leave(audio::ImuseSequencer &sequencer, const std::string &marker) {
    if (!marker.starts_with("to ") || marker.size() < 4) {
        _wait = Wait::kNothing;
        return;
    }
    const bool isSlow = marker.compare(4, 4, "slow") == 0;
    if (isSlow != (_mood == MissionMood::kStalk))
        return;
    _left = sequencer.place();
    _bridge = marker[3] - 'A' + 1;
    sequencer.jump({_bridge, 1, 1, 0}, true);
    _wait = Wait::kToCross;
}

// 0x24a1e
void MissionTunes::cross(audio::ImuseSequencer &sequencer, const std::string &marker) {
    if (const std::vector<int> places = placesIn(marker); !places.empty()) {
        const int place = places[size_t(_pick(int(places.size())))];
        sequencer.jump({_bridge, place - 1, kLastBeat, kTickToCross}, true);
    } else if (marker == kStartNew) {
        const Tune &tune = tuneOf(_mood);
        if (_playing == &tune) { // the mood came back meanwhile
            sequencer.jump({1, _left.measure, _left.beat, kTickToCross}, true);
            _wait = Wait::kNothing;
            return;
        }
        _playing = &tune;
        sequencer.handOver(tune.music, kStepsTogether);
        wait(Wait::kToEnter, tune);
    }
}

// 0x24bb4
void MissionTunes::enter(audio::ImuseSequencer &sequencer, const std::string &marker) {
    if (const std::vector<int> places = placesIn(marker); !places.empty()) {
        Tune &tune = tuneOf(_mood);
        const auto pick = [&] { return places[size_t(_pick(int(places.size())))]; };
        int place = pick();
        for (int again = 0; again < 2 && place == tune.lastPlace; ++again)
            place = pick();
        tune.lastPlace = place;
        sequencer.jump({1, place - 1, kLastBeat, kTickToEnter}, false);
        _wait = Wait::kNothing;
    } else if (marker == kNoPlaces) {
        _wait = Wait::kNothing;
    }
}

// The measures that a marker names for the way between the moods, as "from
// fight 16,32" does in the new tune, or "stalk trans 10" in the piece before
// it (0x24cf1).
std::vector<int> MissionTunes::placesIn(const std::string &marker) const {
    constexpr std::string_view kFrom = "from ";
    const bool isFrom = marker.starts_with(kFrom);
    const std::string_view word = wordFor(isFrom ? otherThan(_mood) : _mood);
    std::string_view rest = std::string_view(marker).substr(isFrom ? kFrom.size() : 0);
    if (!rest.starts_with(word))
        return {};
    std::vector<int> out;
    int place = -1; // no digits so far
    const auto end = [&] {
        if (place > 0)
            out.push_back(place);
        const bool isLast = place == 0;
        place = -1;
        return isLast;
    };
    for (const char c : rest) {
        if (c >= '0' && c <= '9')
            place = std::min(std::max(place, 0) * 10 + (c - '0'), 9999);
        else if (end())
            return out;
    }
    end();
    return out;
}

MissionMusic::MissionMusic(audio::ImusePlayer &player, const GameFiles &files, int mission)
    : _player(player), _tunes([random = std::mt19937(std::random_device{}())](int count) mutable {
          return int(random::below(random, uint32_t(count)));
      }) {
    _tunes.open(files, mission);
    _player.conduct([this](audio::ImuseSequencer &sequencer) {
        sequencer.stop();
        sequencer.onMarker([this, &sequencer](const std::string &marker) { _tunes.pass(sequencer, marker); });
    });
}

MissionMusic::~MissionMusic() {
    _player.conduct([](audio::ImuseSequencer &sequencer) {
        sequencer.onMarker({});
        sequencer.stop();
    });
    _player.pause(false);
}

void MissionMusic::setVolume(int volume) {
    _volume = volume;
    if (!_paused)
        _player.setVolume(volume);
}

void MissionMusic::setMood(MissionMood mood) {
    _player.conduct([&](audio::ImuseSequencer &sequencer) { _tunes.setMood(sequencer, mood); });
}

// 0x19fa7
void MissionMusic::pause(bool on) {
    _paused = on;
    _player.pause(on);
    _player.setVolume(on ? 0 : _volume);
}

} // namespace reluva::jedi
