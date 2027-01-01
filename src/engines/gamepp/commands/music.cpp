// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/music.h"

#include "common/log.h"
#include "engines/gamepp/commands/settings.h"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kMusic = 0x390;

constexpr const char *kExtension = ".imu";

// In milliseconds. The program gives the second and third in sixtieths of a second.
constexpr uint32_t kCross = 800;    // from one piece to the next (0x6b2850)
constexpr uint32_t kFadeOut = 2000; // to silence
constexpr uint32_t kGiveUp = 1000;  // when the next piece can't be read

struct Row {
    uint32_t first;
    uint32_t last;
    std::string_view piece; // "" for one that leaves the music as it is
};

// The program's table (0x8595e0).
constexpr auto kStates = std::to_array<Row>({
    {1, 1, "0001 - GeeSarge"},
    {2, 2, "0002 - ListenUp"},
    {3, 3, "0003 - Intrigue"}, // not on the disc
    {4, 4, "0004 - EvilOrders"},
    {5, 5, "0005 - Chastened"},
    {6, 6, "1209 - Scenario"},
    {7, 7, "0007 - EmpireHangar"},
    {8, 8, "Imperial Rage"},
    {9, 9, "0009 - Vader"},
    {10, 10, "0010 - Attaboy"},
    {11, 11, ""},
    {12, 13, "Romans"},
    {14, 14, "0002 - ListenUp"},
    {15, 15, "0015 - RebelBrief"},
    {16, 16, "0016 - Ewoks"},
    {17, 17, "Veers"},
    {18, 23, "Imperial Rage"},
    {1001, 1002, "1001 - Tatooine1"},
    {1003, 1003, "1003 - Tatooine3"},
    {1011, 1012, "1081 - ReturnRuul1"},
    {1021, 1022, "1021 - Sarapin1"},
    {1031, 1031, "1031 - Yavin"},
    {1041, 1041, "1041 - Hoth"},
    {1051, 1051, "1051 - Endor"},
    {1061, 1063, "Imperial Remix"},
    {1071, 1071, "1071 - Kalaan"},
    {1081, 1082, "1081 - ReturnRuul1"},
    {1091, 1092, "1091 - Trasse1"},
    {1101, 1102, "1061 - Abridon1"},
    {1111, 1111, "1111 - StrikebackEndor"},
    {1121, 1122, "1121 - Coruscant1"},
    {1123, 1123, "1123 - Coruscant3"},
    {1201, 1201, "1201 - OpeningScreen"},
    {1202, 1202, "1202 - MasterScreen"},
    {1203, 1203, "Imperial Rage"},
    {1204, 1204, "1201 - OpeningScreen"},
    {1205, 1205, "1202 - MasterScreen"},
    {1206, 1206, "1209 - Scenario"},
    {1207, 1207, "1202 - MasterScreen"},
    {1208, 1208, "1209 - Scenario"},
    {1209, 1209, "1202 - MasterScreen"},
    {1210, 1211, "1201 - OpeningScreen"},
    {1212, 1212, "1202 - MasterScreen"},
    {1213, 1214, "1201 - OpeningScreen"},
});

} // namespace

void FadingStream::fadeTo(float volume, uint32_t milliseconds) {
    const std::scoped_lock lock(_mutex);
    _from = _length ? _from + (_to - _from) * float(_done) / float(_length) : _to;
    _to = volume;
    _length = size_t(milliseconds) * size_t(rate()) / 1000;
    _done = 0;
    _started = true;
}

int FadingStream::read(int16_t *out, int samples) {
    if (ended())
        return 0;
    const int got = _stream->read(out, samples);
    const std::scoped_lock lock(_mutex);
    const int channels = stereo() ? 2 : 1;
    for (int i = 0; i < got; ++i) {
        const float volume = _length ? _from + (_to - _from) * float(_done) / float(_length) : _to;
        out[i] = int16_t(float(out[i]) * volume);
        if (i % channels == channels - 1)
            _done = std::min(_done + 1, _length);
    }
    return got;
}

bool FadingStream::ended() const {
    const std::scoped_lock lock(_mutex);
    return _stream->ended() || (_started && _to <= 0 && _done >= _length);
}

MusicCommands::State MusicCommands::stateOf(uint32_t number) {
    const auto row = std::ranges::find_if(kStates, [=](const Row &r) { return number >= r.first && number <= r.last; });
    if (row == kStates.end())
        return {.change = Change::kSilence, .piece = {}};
    if (row->piece.empty())
        return {.change = Change::kNothing, .piece = {}};
    return {.change = Change::kPiece, .piece = row->piece};
}

MusicCommands::MusicCommands(ScriptMachine &machine, const GameFiles &files, const SettingsCommands &settings)
    : _files(files), _settings(settings) {
    enum : uint32_t {
        kPause = 5,
        kResume = 0xa,
        kPeriodic = 0xf,
        kSetState = 0x14,
        kSetSequence = 0x19,
        kSetHook = 0x1e
    };
    for (const auto &[command, paused] : {std::pair(kPause, true), std::pair(kResume, false)})
        machine.setCommand(kMusic, command, [this, paused = paused](ScriptCall &) {
            if (_mixer)
                _mixer->setPaused(_handle, paused);
        });
    machine.setCommand(kMusic, kPeriodic, [this](ScriptCall &) {
        if (_mixer)
            _mixer->setVolume(_handle, volume());
    });
    machine.setCommand(kMusic, kSetState, [this](ScriptCall &c) { enter(c.words[0]); });
    // The program's only sequence is the empty one (0x6b2570).
    machine.setCommand(kMusic, kSetSequence, [](ScriptCall &) {});
    machine.setCommand(kMusic, kSetHook, [this](ScriptCall &c) {
        if (_music && c.words[0] == _state)
            _music->setHook(c.bits(1));
    });
}

int MusicCommands::volume() const {
    return int(_settings.volume(SettingsCommands::kMusicVolume) * audio::kMaxVolume);
}

void MusicCommands::setMixer(audio::Mixer *mixer) {
    if (_mixer)
        _mixer->stop(_handle);
    _mixer = mixer;
    _music.reset();
    _fading.reset();
    _handle = audio::kNoSound;
    change(stateOf(_state));
}

void MusicCommands::enter(uint32_t number) {
    // A number that isn't a state is taken for the empty one.
    const State state = stateOf(number);
    if (state.change == Change::kSilence)
        number = kNoMusic;
    if (number != std::exchange(_state, number))
        change(state);
}

void MusicCommands::leave(uint32_t milliseconds) {
    if (_fading)
        _fading->fadeTo(0, milliseconds);
}

void MusicCommands::change(const State &state) {
    if (!_mixer || state.change == Change::kNothing)
        return;
    if (state.change == Change::kSilence)
        return leave(kFadeOut);
    // The same piece goes on, or goes on fading.
    if (_mixer->isPlaying(_handle) && _piece == state.piece)
        return;
    std::vector<uint8_t> data;
    auto music = std::make_shared<audio::ImuseMusic>();
    const std::string file = std::string(state.piece) + kExtension;
    Error err = _files.readMusic(file, data);
    if (!err)
        err = music->load(std::move(data));
    if (err) {
        log::warning("%s: %s", file.c_str(), err.message.c_str());
        return leave(kGiveUp);
    }
    const bool first = !_mixer->isPlaying(_handle);
    leave(kCross);
    _piece = state.piece;
    _music = std::make_shared<audio::ImuseStream>(std::move(music));
    _fading = std::make_shared<FadingStream>(_music);
    _fading->fadeTo(1, first ? 0 : kCross);
    _handle = _mixer->play(_fading, audio::SoundType::kMusic, volume());
}

} // namespace reluva::gamepp
