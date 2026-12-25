// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/noid/game/game_sound.h"

#include "audio/adlib_song.h"
#include "engines/noid/game/pc_clock.h"
#include "engines/noid/game_data.h"

#include <algorithm>
#include <utility>

namespace reluva::noid {

namespace {

constexpr double kClocksPerMicro = audio::kPcTimerRate / 1e6;
constexpr double kClocksPerBit = audio::kPcTimerRate / kSpeakerBitRate;
constexpr int kLowestTone = 19; // Hz (095b:00b3)

// How far ahead of what's heard the speaker's sound is kept, in
// thousandths of a second: enough for a late wait, too little to notice.
// Once it's below the least, or beyond the most, it's put right.
constexpr int kAhead = 80;
constexpr int kLeastAhead = 25;
constexpr int kMostAhead = 250;

// Beside the AdLib, about as loud as DOSBox has it.
constexpr int kSpeakerVolume = audio::kMaxVolume * 9 / 20;

bool bitAt(const SpeakerSound &sound, size_t i) {
    return (sound[i / 8] >> (7 - i % 8) & 1) != 0;
}

} // namespace

GameSound::GameSound(audio::Mixer *mixer, const GameData &data, MusicDevice device)
    : _mixer(mixer), _data(data), _device(device), _speaker(mixer ? mixer->outputRate() : 1) {
    if (!_mixer)
        return;
    _stream = std::make_shared<audio::SoundStream>(_mixer->outputRate(), 1);
    _streamHandle = _mixer->playStream(_stream, audio::SoundType::kEffects, kSpeakerVolume, 0, 0);
}

GameSound::~GameSound() {
    if (!_mixer)
        return;
    _mixer->stop(_songHandle);
    _mixer->stop(_streamHandle);
}

// 0525:00eb.
void GameSound::obey(Command command) {
    switch (command) {
    case Command::kMusic:
        _musicOn = !_musicOn;
        break;
    case Command::kTones:
        _tonesOn = !_tonesOn;
        if (!_tonesOn)
            quiet();
        return;
    case Command::kClipTunes:
        _clipped = !_clipped;
        return;
    case Command::kSamples:
        _samplesOn = !_samplesOn;
        return;
    case Command::kAllSound:
        // They all go by what the tones were.
        quiet();
        _tonesOn = !_tonesOn;
        _musicOn = _samplesOn = _tonesOn;
        break;
    default:
        return;
    }
    if (_musicOn)
        resumeMusic();
    else
        holdMusic();
}

// 095b:0031.
void GameSound::play(int n) {
    _held = !_musicOn;
    if (_device == MusicDevice::kSpeaker) {
        _tune = size_t(n) < _data.tables.tunes.size() ? &_data.tables.tunes[size_t(n)] : nullptr;
        _note = 0;
        _untilNote = 1;
        return;
    }
    if (!_mixer)
        return;
    _mixer->stop(std::exchange(_songHandle, audio::kNoSound));
    _song.reset();
    if (size_t(n) >= _data.songs.size())
        return;
    _song = std::make_shared<audio::AdLibPlayer>(_data.songs[size_t(n)], _data.instruments, _mixer->outputRate(), 0);
    _song->setHeld(_held);
    _songHandle = _mixer->play(_song, audio::SoundType::kMusic);
}

void GameSound::holdMusic() {
    if (std::exchange(_held, true))
        return;
    if (_song)
        _song->setHeld(true);
    if (_device == MusicDevice::kSpeaker)
        quiet();
}

void GameSound::resumeMusic() {
    _held = !_musicOn;
    if (_song)
        _song->setHeld(_held);
}

// 095b:00b3. The counter is only started, and the speaker put on it, if
// neither is so already.
void GameSound::tone(int pitch) {
    if (!_tonesOn || pitch < kLowestTone)
        return;
    if (!_speaker.on())
        _speaker.setPort(true, true);
    _speaker.setDivisor(uint16_t(int(audio::kPcTimerRate) / pitch));
}

// 095b:00df.
void GameSound::quiet() {
    _speaker.setPort(false, false);
}

// 0a04:03bd. With those off, the game waits a thousandth of a second for
// every two bytes.
int64_t GameSound::sample(const SpeakerSound &sound) {
    if (!_samplesOn)
        return int64_t(sound.size() / 2) * 1000;
    if (_mixer)
        _sample = &sound;
    _bit = 0;
    _untilBit = kClocksPerBit;
    return int64_t(double(sound.size() * 8) * kClocksPerBit / kClocksPerMicro);
}

// The next note, once the last one's over (0cc8:016f).
void GameSound::tick() {
    if (!_tune || _tune->empty() || _held)
        return;
    if (_clipped)
        quiet();
    if (--_untilNote > 0)
        return;
    const audio::SpeakerNote note = (*_tune)[_note];
    if (note.divisor) {
        _speaker.setPort(true, true);
        _speaker.setDivisor(note.divisor);
    } else {
        quiet();
    }
    _untilNote = note.ticks;
    _note = (_note + 1) % _tune->size();
}

void GameSound::makeSpeaker(int64_t until, std::vector<int16_t> &out) {
    double clocks = double(until - _time) * kClocksPerMicro;
    _time = until;
    // A sampled sound has the speaker to itself: a note that starts
    // meanwhile is gone with the next bit (0c9e:000a).
    while (_sample && _bit < _sample->size() * 8 && clocks > 0) {
        const double part = std::min(clocks, _untilBit);
        _speaker.hold(bitAt(*_sample, _bit), part, out);
        clocks -= part;
        _untilBit -= part;
        if (_untilBit <= 0) {
            ++_bit;
            _untilBit = kClocksPerBit;
        }
    }
    _speaker.pass(clocks, out);
}

void GameSound::pass(int64_t micros) {
    if (!_mixer)
        return;
    std::vector<int16_t> samples;
    const int64_t until = _time + micros;
    for (; timeOfTick(_nextTick) <= until; ++_nextTick) {
        makeSpeaker(timeOfTick(_nextTick), samples);
        tick();
    }
    makeSpeaker(until, samples);
    // The speaker is left as a sampled sound's last bit has it.
    if (const SpeakerSound *over = std::exchange(_sample, nullptr); over && !over->empty())
        _speaker.setPort(false, bitAt(*over, over->size() * 8 - 1));
    keepAhead(samples);
    _stream->push(samples.data(), samples.size());
}

// The system's clock and the sound card's never agree for long, and a game
// held up gives no sound: silence is put in, or something left out.
void GameSound::keepAhead(std::vector<int16_t> &samples) {
    const auto frames = [this](int thousandths) { return size_t(_mixer->outputRate()) * size_t(thousandths) / 1000; };
    const size_t queued = _stream->queued();
    if (queued < frames(kLeastAhead))
        samples.insert(samples.begin(), frames(kAhead) - queued, 0);
    else if (queued > frames(kMostAhead))
        samples.erase(samples.begin(),
                      samples.begin() + std::ptrdiff_t(std::min(samples.size(), queued - frames(kAhead))));
}

} // namespace reluva::noid
